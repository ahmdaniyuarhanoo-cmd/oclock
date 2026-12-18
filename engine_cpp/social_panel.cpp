// social_panel.cpp
#include "social_panel.hpp"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <sstream>

#if defined(__ANDROID__)
#include <jni.h>
#endif

namespace {

#if defined(__ANDROID__)
// SCREEN_ORIENTATION_PORTRAIT = 1
// SCREEN_ORIENTATION_SENSOR_LANDSCAPE = 6
constexpr int ANDROID_SCREEN_ORIENTATION_PORTRAIT = 1;
constexpr int ANDROID_SCREEN_ORIENTATION_SENSOR_LANDSCAPE = 6;

void setAndroidPortraitOrientation(bool portrait) {
    SDL_SetHint(
        SDL_HINT_ORIENTATIONS,
        portrait ? "Portrait" : "LandscapeLeft LandscapeRight"
    );

    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env == nullptr || activity == nullptr) {
        if (env != nullptr && activity != nullptr) {
            env->DeleteLocalRef(activity);
        }
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass != nullptr) {
        jmethodID setRequestedOrientation =
            env->GetMethodID(activityClass, "setRequestedOrientation", "(I)V");
        if (setRequestedOrientation != nullptr) {
            const int orientation = portrait
                ? ANDROID_SCREEN_ORIENTATION_PORTRAIT
                : ANDROID_SCREEN_ORIENTATION_SENSOR_LANDSCAPE;
            env->CallVoidMethod(activity, setRequestedOrientation, orientation);
        }
        env->DeleteLocalRef(activityClass);
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    env->DeleteLocalRef(activity);
}
#endif

struct PageVert {
    float x;
    float y;
    float u;
    float v;
};

std::string trimSpaces(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\r' || s.front() == '\n' || s.front() == '\t')) {
        s.erase(s.begin());
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n' || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

std::string upperAscii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc >= 32 && uc <= 126) {
            out.push_back(static_cast<char>(std::toupper(static_cast<int>(uc))));
        }
    }
    return out;
}

bool matchText(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return upperAscii(hay).find(upperAscii(needle)) != std::string::npos;
}

inline void drawCenteredButtonLabel(
    const PixelFont& font,
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& label,
    float btnX,
    float btnY,
    float btnW,
    float btnH,
    const glm::vec4& color,
    float minScale = 1.0f,
    float maxScaleCap = 4.0f
) {
    if (label.empty() || btnW <= 0.0f || btnH <= 0.0f) return;

    const float lh1 = font.lineHeight(1.0f);
    const float maxScaleByH = (lh1 > 0.0f) ? ((btnH * 0.60f) / lh1) : minScale;

    const float w1 = font.measureTextWidth(label, 1.0f);
    const float maxScaleByW = (w1 > 0.0f) ? ((btnW * 0.86f) / w1) : maxScaleByH;

    float scale = std::min({maxScaleByH, maxScaleByW, maxScaleCap});
    if (scale < minScale) {
        scale = std::min(maxScaleByW, minScale);
    }

    const float textW = font.measureTextWidth(label, scale);
    const float textH = font.lineHeight(scale);
    const float tx = std::round(btnX + (btnW - textW) * 0.5f);
    const float ty = std::round(btnY + (btnH - textH) * 0.5f);

    font.drawText(uiShader, screenW, screenH, label, tx, ty, scale, color, false);
}

} // namespace

SocialPanel::~SocialPanel() {
    netManager_.stop();
    endInput();
    if (ditherTex_ != 0) glDeleteTextures(1, &ditherTex_);
    if (quadVbo_ != 0) glDeleteBuffers(1, &quadVbo_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
}

std::string SocialPanel::resolveSavePath() {
    std::string dir;
    char* prefPath = SDL_GetPrefPath("oclock", "oclock_block");
    if (prefPath != nullptr) {
        dir = prefPath;
        SDL_free(prefPath);
    }
    return dir + "social_account.sav";
}

void SocialPanel::registerKnownUserIfMissing(const std::string& user) {
    if (user.empty()) return;
    if (std::find(knownUsers_.begin(), knownUsers_.end(), user) == knownUsers_.end()) {
        knownUsers_.push_back(user);
    }
}

void SocialPanel::saveAccountState() const {
    const std::string path = resolveSavePath();
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return;

    out << "OCLOCK_SOCIAL_SAVE_V1\n";
    out << "ACTIVE\t" << (loggedIn_ ? accountName_ : "") << "\n";
    for (const auto& kv : registeredAccounts_) {
        if (!kv.first.empty() && kv.second.size() >= 8) {
            out << "ACCOUNT\t" << kv.first << "\t" << kv.second << "\n";
        }
    }
}

void SocialPanel::loadAccountState() {
    registeredAccounts_.clear();
    accountName_.clear();
    authUserInput_.clear();
    authPassInput_.clear();
    loggedIn_ = false;

    const std::string path = resolveSavePath();
    std::ifstream in(path, std::ios::in);
    if (!in.is_open()) return;

    std::string activeUser;
    std::string line;
    while (std::getline(in, line)) {
        line = trimSpaces(line);
        if (line.empty() || line == "OCLOCK_SOCIAL_SAVE_V1") continue;

        if (line.rfind("ACTIVE\t", 0) == 0) {
            activeUser = trimSpaces(upperAscii(line.substr(7)));
        } else if (line.rfind("ACCOUNT\t", 0) == 0) {
            std::string rest = line.substr(8);
            size_t tabPos = rest.find('\t');
            if (tabPos != std::string::npos) {
                std::string user = trimSpaces(upperAscii(rest.substr(0, tabPos)));
                std::string pass = trimSpaces(rest.substr(tabPos + 1));
                if (!user.empty() && pass.size() >= 8) {
                    registeredAccounts_[user] = pass;
                    registerKnownUserIfMissing(user);
                }
            }
        }
    }

    if (!activeUser.empty() && registeredAccounts_.find(activeUser) != registeredAccounts_.end()) {
        accountName_ = activeUser;
        loggedIn_ = true;
    }
}

void SocialPanel::logoutAccount() {
    loggedIn_ = false;
    accountName_.clear();
    authUserInput_.clear();
    authPassInput_.clear();
    authStatusMsg_.clear();
    authMode_ = AuthMode::Login;
    plusMenuOpen_ = false;
    pollModalOpen_ = false;
    membersModalOpen_ = false;
    searchOpen_ = false;
    searchQuery_.clear();
    remoteUserHits_.clear();
    remoteGroupHits_.clear();
    wizardStep_ = WizardStep::None;
    mobileChatActive_ = false;
    saveAccountState();
    beginInput(InputField::AuthUsername);
}

bool SocialPanel::init() {
    const PageVert verts[6] = {
        {0.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 1.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},

        {0.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {0.0f, 1.0f, 0.0f, 1.0f}
    };

    if (quadVao_ == 0) glGenVertexArrays(1, &quadVao_);
    if (quadVbo_ == 0) glGenBuffers(1, &quadVbo_);

    glBindVertexArray(quadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(PageVert), reinterpret_cast<const void*>(offsetof(PageVert, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PageVert), reinterpret_cast<const void*>(offsetof(PageVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    if (ditherTex_ == 0) glGenTextures(1, &ditherTex_);

    engine::net::NetworkSocialConfig netCfg;
    netCfg.registryBaseUrl = "https://oclock-game-default-rtdb.europe-west1.firebasedatabase.app/";
    netCfg.useFirebaseRest = true;
    netCfg.localUdpPort = 7777;
    netCfg.bindIp = "0.0.0.0";
    netCfg.requestTimeoutSec = 8;
    netManager_.start(netCfg);

    loadAccountState();
    return true;
}

bool SocialPanel::contains(const RectF& r, float px, float py) {
    return (px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h);
}

void SocialPanel::setOpen(bool o) {
    open_ = o;
    mobileChatActive_ = false;

    if (!open_) {
        endInput();
        plusMenuOpen_ = false;
        pollModalOpen_ = false;
        membersModalOpen_ = false;
        searchOpen_ = false;
        searchFlashTimer_ = 0.0f;
        wizardStep_ = WizardStep::None;
        authStatusMsg_.clear();
    } else {
        topTab_ = TopTab::Friends;
        plusMenuOpen_ = false;
        pollModalOpen_ = false;
        membersModalOpen_ = false;
        searchFlashTimer_ = 0.0f;
        if (!loggedIn_) {
            beginInput(InputField::AuthUsername);
        }
    }

#if defined(__ANDROID__)
    setAndroidPortraitOrientation(open_);
#endif
}

void SocialPanel::toggleOpen() {
    setOpen(!open_);
}

void SocialPanel::beginInput(InputField field) {
    activeInput_ = field;
    if (activeInput_ != InputField::None) {
        SDL_StartTextInput();
    }
}

void SocialPanel::endInput() {
    activeInput_ = InputField::None;
    SDL_StopTextInput();
}

void SocialPanel::triggerRemoteSearch() {
    const std::string q = trimSpaces(searchQuery_);
    if (q.empty()) {
        remoteUserHits_.clear();
        remoteGroupHits_.clear();
        return;
    }
    netManager_.searchUsersAsync(q);
    netManager_.searchPublicGroupsAsync(q);
}

void SocialPanel::appendInput(const char* utf8Text) {
    if (utf8Text == nullptr || activeInput_ == InputField::None) return;
    std::string* target = nullptr;
    size_t limit = 24;
    switch (activeInput_) {
        case InputField::AuthUsername:  target = &authUserInput_; limit = 16; break;
        case InputField::AuthPassword:  target = &authPassInput_; limit = 24; break;
        case InputField::UnifiedSearch: target = &searchQuery_;   limit = 18; break;
        case InputField::NewGroupName:  target = &draftGroupName_; limit = 20; break;
        case InputField::ChatMessage:   target = &draftMessage_;  limit = 38; break;
        case InputField::PollQuestion:  target = &draftPollQ_;    limit = 30; break;
        default: break;
    }
    if (!target) return;

    bool changed = false;
    for (const char* p = utf8Text; *p != '\0'; ++p) {
        unsigned char uc = static_cast<unsigned char>(*p);
        if (uc >= 32 && uc <= 126 && target->size() < limit) {
            char ch = static_cast<char>(uc);
            if (activeInput_ != InputField::AuthPassword) {
                ch = static_cast<char>(std::toupper(static_cast<int>(uc)));
            }
            target->push_back(ch);
            changed = true;
        }
    }

    if (changed && activeInput_ == InputField::UnifiedSearch) {
        triggerRemoteSearch();
    }
}

void SocialPanel::popInput() {
    std::string* target = nullptr;
    switch (activeInput_) {
        case InputField::AuthUsername:  target = &authUserInput_; break;
        case InputField::AuthPassword:  target = &authPassInput_; break;
        case InputField::UnifiedSearch: target = &searchQuery_;   break;
        case InputField::NewGroupName:  target = &draftGroupName_; break;
        case InputField::ChatMessage:   target = &draftMessage_;  break;
        case InputField::PollQuestion:  target = &draftPollQ_;    break;
        default: break;
    }
    if (target && !target->empty()) {
        target->pop_back();
        if (activeInput_ == InputField::UnifiedSearch) {
            triggerRemoteSearch();
        }
    }
}

void SocialPanel::handleTextInput(const char* utf8Text) {
    if (!open_) return;
    appendInput(utf8Text);
}

void SocialPanel::handleBackspace() {
    if (!open_) return;
    popInput();
}

void SocialPanel::update(float dt) {
    dt = std::clamp(dt, 0.0f, 0.1f);

    std::vector<engine::net::SocialEvent> netEvents;
    netManager_.pollIncomingEvents(netEvents);

    for (auto& ev : netEvents) {
        switch (ev.type) {
            case engine::net::SocialEventType::SearchUsersResult: {
                if (ev.success) {
                    remoteUserHits_ = ev.users;
                    for (const auto& u : ev.users) {
                        std::string upName = upperAscii(u.username);
                        if (!upName.empty()) {
                            registerKnownUserIfMissing(upName);
                            if (!u.endpoint.ip.empty() && u.endpoint.port != 0) {
                                knownUserEndpoints_[upName] = u.endpoint;
                                for (auto& f : friendsList_) {
                                    if (f.peerName == upName) {
                                        f.peerEndpoint = u.endpoint;
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            }

            case engine::net::SocialEventType::SearchGroupsResult: {
                if (ev.success) {
                    remoteGroupHits_ = ev.groups;
                    for (const auto& g : ev.groups) {
                        std::string gName = upperAscii(g.name);
                        if (!gName.empty() &&
                            std::find(publicDirectoryGroups_.begin(), publicDirectoryGroups_.end(), gName) == publicDirectoryGroups_.end()) {
                            publicDirectoryGroups_.push_back(gName);
                        }
                    }
                }
                break;
            }

            case engine::net::SocialEventType::P2PChatMessage: {
                std::string sender = upperAscii(trimSpaces(ev.senderUsername));
                if (sender.empty()) sender = "PEER";

                engine::net::PeerEndpoint senderEp{ev.senderIp, ev.senderPort};
                if (!senderEp.ip.empty() && senderEp.port != 0) {
                    knownUserEndpoints_[sender] = senderEp;
                }
                registerKnownUserIfMissing(sender);

                DirectThread* targetThread = nullptr;
                for (auto& f : friendsList_) {
                    if (f.peerName == sender) {
                        targetThread = &f;
                        break;
                    }
                }
                if (targetThread == nullptr) {
                    DirectThread newThread;
                    newThread.peerName = sender;
                    newThread.isPublic = false;
                    newThread.peerEndpoint = senderEp;
                    newThread.members = {accountName_.empty() ? "ME" : accountName_, sender};
                    friendsList_.push_back(std::move(newThread));
                    targetThread = &friendsList_.back();
                    if (selectedFriendIdx_ < 0) {
                        selectedFriendIdx_ = static_cast<int>(friendsList_.size()) - 1;
                    }
                } else if (!senderEp.ip.empty() && senderEp.port != 0) {
                    targetThread->peerEndpoint = senderEp;
                }

                targetThread->messages.push_back({false, sender, ev.payload, "", false, "", 0, 0});
                break;
            }

            default:
                break;
        }
    }

    if (!open_) return;

    if (searchFlashTimer_ > 0.0f) {
        searchFlashTimer_ = std::max(0.0f, searchFlashTimer_ - dt);
    }

    if (wizardStep_ == WizardStep::Step4Loading) {
        wizardTimer_ += dt;
        if (wizardTimer_ >= WIZARD_LOADING_SEC) {
            finishWizardGroup();
        }
    }
}

void SocialPanel::submitAuth(UiLanguage lang) {
    const bool isAr = (lang == UiLanguage::AR);
    std::string user = trimSpaces(upperAscii(authUserInput_));
    if (user.empty()) {
        authStatusMsg_ = isAr ? "ادخل اسم الحساب" : "ENTER ACCOUNT NAME";
        return;
    }
    if (authPassInput_.size() < 8) {
        authStatusMsg_ = isAr ? "كلمة المرور 8 احرف على الاقل" : "PASSWORD MIN 8 CHARS";
        return;
    }

    const std::string rawPass = authPassInput_;
    engine::net::PeerEndpoint myEp{"0.0.0.0", netManager_.localUdpPort()};

    if (authMode_ == AuthMode::CreateAccount) {
        if (registeredAccounts_.find(user) != registeredAccounts_.end()) {
            authStatusMsg_ = isAr ? "اسم الحساب مستخدم مسبقا" : "ACCOUNT ALREADY EXISTS";
            return;
        }
        registeredAccounts_[user] = rawPass;
        registerKnownUserIfMissing(user);
        accountName_ = user;
        authPassInput_.clear();
        authStatusMsg_.clear();
        loggedIn_ = true;
        saveAccountState();
        endInput();

        netManager_.registerUserAsync(user, rawPass, myEp);
    } else {
        auto it = registeredAccounts_.find(user);
        bool isNewLocal = false;
        if (it == registeredAccounts_.end()) {
            registeredAccounts_[user] = rawPass;
            registerKnownUserIfMissing(user);
            accountName_ = user;
            isNewLocal = true;
        } else if (it->second != rawPass) {
            authStatusMsg_ = isAr ? "كلمة المرور غير صحيحة" : "WRONG PASSWORD";
            return;
        } else {
            accountName_ = user;
        }
        authPassInput_.clear();
        authStatusMsg_.clear();
        loggedIn_ = true;
        saveAccountState();
        endInput();

        if (isNewLocal || netManager_.isRunning()) {
            netManager_.registerUserAsync(user, rawPass, myEp);
        }
    }
}

DirectThread* SocialPanel::currentThread() {
    if (topTab_ == TopTab::Friends) {
        if (selectedFriendIdx_ >= 0 && selectedFriendIdx_ < static_cast<int>(friendsList_.size())) {
            return &friendsList_[selectedFriendIdx_];
        }
    } else {
        if (selectedGroupIdx_ >= 0 && selectedGroupIdx_ < static_cast<int>(groupsList_.size())) {
            DirectThread& g = groupsList_[selectedGroupIdx_];
            if (!g.members.empty()) return &g;
        }
    }
    return nullptr;
}

const DirectThread* SocialPanel::currentThread() const {
    return const_cast<SocialPanel*>(this)->currentThread();
}

std::vector<SocialPanel::SearchHit> SocialPanel::computeSearchHits() const {
    std::vector<SearchHit> hits;
    if (!searchOpen_ || searchQuery_.empty()) return hits;

    auto alreadyAdded = [&](const std::string& lbl, bool grp) {
        for (const auto& h : hits) {
            if (h.label == lbl && h.isGroup == grp) return true;
        }
        return false;
    };

    for (const auto& u : remoteUserHits_) {
        std::string uname = upperAscii(u.username);
        if (!uname.empty() && uname != accountName_ && matchText(uname, searchQuery_)) {
            if (!alreadyAdded(uname, false)) {
                hits.push_back({uname, false, false, u.endpoint});
                if (hits.size() >= 6) return hits;
            }
        }
    }

    for (const auto& g : remoteGroupHits_) {
        std::string gname = upperAscii(g.name);
        if (!gname.empty() && matchText(gname, searchQuery_)) {
            if (!alreadyAdded(gname, true)) {
                hits.push_back({gname, true, true, {}});
                if (hits.size() >= 6) return hits;
            }
        }
    }

    for (const auto& u : knownUsers_) {
        if (u != accountName_ && matchText(u, searchQuery_) && !alreadyAdded(u, false)) {
            engine::net::PeerEndpoint ep{};
            auto epIt = knownUserEndpoints_.find(u);
            if (epIt != knownUserEndpoints_.end()) ep = epIt->second;
            hits.push_back({u, false, false, ep});
            if (hits.size() >= 6) return hits;
        }
    }
    for (const auto& g : publicDirectoryGroups_) {
        if (matchText(g, searchQuery_) && !alreadyAdded(g, true)) {
            hits.push_back({g, true, true, {}});
            if (hits.size() >= 6) return hits;
        }
    }
    return hits;
}

void SocialPanel::addOrOpenSearchHit(const SearchHit& hit) {
    if (!hit.isGroup) {
        topTab_ = TopTab::Friends;
        for (size_t i = 0; i < friendsList_.size(); ++i) {
            if (friendsList_[i].peerName == hit.label) {
                if (!hit.endpoint.ip.empty() && hit.endpoint.port != 0) {
                    friendsList_[i].peerEndpoint = hit.endpoint;
                }
                selectedFriendIdx_ = static_cast<int>(i);
                searchOpen_ = false;
                searchQuery_.clear();
                endInput();
                return;
            }
        }
        DirectThread t;
        t.peerName = hit.label;
        t.isPublic = false;
        t.peerEndpoint = hit.endpoint;
        if ((t.peerEndpoint.ip.empty() || t.peerEndpoint.port == 0) &&
            knownUserEndpoints_.count(hit.label) > 0) {
            t.peerEndpoint = knownUserEndpoints_[hit.label];
        }
        t.members = {accountName_, hit.label};
        t.messages.push_back({false, hit.label, "HELLO! READY TO CHAT", "DM", false, "", 0, 0});
        friendsList_.push_back(t);
        selectedFriendIdx_ = static_cast<int>(friendsList_.size()) - 1;
    } else {
        topTab_ = TopTab::Groups;
        for (size_t i = 0; i < groupsList_.size(); ++i) {
            if (groupsList_[i].peerName == hit.label) {
                selectedGroupIdx_ = static_cast<int>(i);
                searchOpen_ = false;
                searchQuery_.clear();
                endInput();
                return;
            }
        }
        DirectThread g;
        g.peerName = hit.label;
        g.isPublic = hit.isPublic;
        g.members = {accountName_, "STARLIGHT", "NOVA_BLOCK"};
        g.messages.push_back({false, "STARLIGHT", "JOINED PUBLIC GROUP", "ROOM", false, "", 0, 0});
        groupsList_.push_back(g);
        selectedGroupIdx_ = static_cast<int>(groupsList_.size()) - 1;
    }
    searchOpen_ = false;
    searchQuery_.clear();
    endInput();
}

void SocialPanel::finishWizardGroup() {
    std::string clean = trimSpaces(draftGroupName_);
    if (clean.empty()) clean = "NEW GUILD";

    DirectThread g;
    g.peerName = clean;
    g.isPublic = draftGroupPublic_;
    g.members.push_back(accountName_);
    for (size_t i = 0; i < friendsList_.size() && i < wizardFriendChecks_.size(); ++i) {
        if (wizardFriendChecks_[i]) {
            g.members.push_back(friendsList_[i].peerName);
        }
    }
    g.messages.push_back({
        true,
        accountName_,
        g.isPublic ? "CREATED PUBLIC GROUP" : "CREATED PRIVATE GROUP",
        "SYSTEM",
        false, "", 0, 0
    });

    if (g.isPublic) {
        netManager_.createPublicGroupAsync(g.peerName, "PUBLIC GUILD BY " + accountName_, g.members.size());
    }

    groupsList_.push_back(g);
    topTab_ = TopTab::Groups;
    selectedGroupIdx_ = static_cast<int>(groupsList_.size()) - 1;
    wizardStep_ = WizardStep::None;
    wizardTimer_ = 0.0f;
    plusMenuOpen_ = false;
    pollModalOpen_ = false;
    membersModalOpen_ = false;
    endInput();
}

void SocialPanel::addMemberToActiveGroup() {
    DirectThread* th = currentThread();
    if (!th || topTab_ != TopTab::Groups) return;
    for (const auto& candidate : knownUsers_) {
        bool exists = (candidate == accountName_);
        for (const auto& m : th->members) {
            if (m == candidate) exists = true;
        }
        if (!exists) {
            th->members.push_back(candidate);
            th->messages.push_back({true, accountName_, "ADDED " + candidate, "MEMBER", false, "", 0, 0});
            return;
        }
    }
}

void SocialPanel::sendTextMessage() {
    DirectThread* th = currentThread();
    if (!th) return;
    std::string msg = trimSpaces(draftMessage_);
    if (msg.empty()) return;

    th->messages.push_back({true, accountName_, msg, "", false, "", 0, 0});
    draftMessage_.clear();

    if (topTab_ == TopTab::Friends) {
        engine::net::PeerEndpoint ep = th->peerEndpoint;
        if ((ep.ip.empty() || ep.port == 0) && knownUserEndpoints_.count(th->peerName) > 0) {
            ep = knownUserEndpoints_[th->peerName];
            th->peerEndpoint = ep;
        }
        if (!ep.ip.empty() && ep.port != 0) {
            netManager_.sendP2PMessage(ep, accountName_, msg);
        }
    } else {
        for (const auto& member : th->members) {
            if (member == accountName_) continue;
            auto it = knownUserEndpoints_.find(member);
            if (it != knownUserEndpoints_.end() && !it->second.ip.empty() && it->second.port != 0) {
                netManager_.sendP2PMessage(it->second, accountName_, msg);
            }
        }
    }
}

void SocialPanel::addPlusAttachment(int optionIdx) {
    DirectThread* th = currentThread();
    if (!th) return;
    if (optionIdx == 0) {
        th->messages.push_back({true, accountName_, "DOC_SPEC.TXT", "[FILE]", false, "", 0, 0});
    } else if (optionIdx == 1) {
        th->messages.push_back({true, accountName_, "PHOTO_" + std::to_string(mediaSeq_++) + ".PNG", "[IMAGE]", false, "", 0, 0});
    } else if (optionIdx == 2) {
        th->messages.push_back({true, accountName_, "CAM_SHOT_" + std::to_string(mediaSeq_++) + ".JPG", "[CAMERA]", false, "", 0, 0});
    } else if (optionIdx == 3) {
        pollModalOpen_ = true;
        beginInput(InputField::PollQuestion);
    }
    plusMenuOpen_ = false;
}

void SocialPanel::handleClick(float px, float py, int screenW, int screenH, UiLanguage lang) {
    if (!open_) return;

    const float fw = static_cast<float>(screenW);
    const bool portraitLayout = (screenH > screenW);
    const float pScale = portraitLayout ? std::clamp(fw / 420.0f, 1.8f, 3.0f) : 1.0f;

    const float topY = portraitLayout ? (12.0f * pScale) : 14.0f;
    const float topH = portraitLayout ? (48.0f * pScale) : 40.0f;
    const float closeW = portraitLayout ? (48.0f * pScale) : 40.0f;

    closePageRect_ = portraitLayout
        ? RectF{fw - (12.0f * pScale) - closeW, topY, closeW, topH}
        : RectF{fw - 54.0f, 14.0f, 40.0f, 40.0f};
    if (contains(closePageRect_, px, py)) {
        setOpen(false);
        return;
    }

    if (portraitLayout && mobileChatActive_ && contains(portraitBackRect_, px, py)) {
        mobileChatActive_ = false;
        plusMenuOpen_ = false;
        pollModalOpen_ = false;
        membersModalOpen_ = false;
        return;
    }

    if (!loggedIn_) {
        if (contains(authTabLoginRect_, px, py)) {
            authMode_ = AuthMode::Login;
            authStatusMsg_.clear();
            beginInput(InputField::AuthUsername);
            return;
        }
        if (contains(authTabCreateRect_, px, py)) {
            authMode_ = AuthMode::CreateAccount;
            authUserInput_.clear();
            authPassInput_.clear();
            authStatusMsg_.clear();
            beginInput(InputField::AuthUsername);
            return;
        }
        if (contains(authUserRect_, px, py)) {
            beginInput(InputField::AuthUsername);
            return;
        }
        if (contains(authPassRect_, px, py)) {
            beginInput(InputField::AuthPassword);
            return;
        }
        if (contains(authSubmitRect_, px, py)) {
            submitAuth(lang);
            return;
        }
        endInput();
        return;
    }

    if (contains(logoutBtnRect_, px, py)) {
        logoutAccount();
        return;
    }

    if (wizardStep_ == WizardStep::Step4Loading) {
        return;
    }

    if (wizardStep_ != WizardStep::None) {
        if (contains(wizardBackRect_, px, py)) {
            endInput();
            if (wizardStep_ == WizardStep::Step1Friends) wizardStep_ = WizardStep::None;
            else if (wizardStep_ == WizardStep::Step2Name) wizardStep_ = WizardStep::Step1Friends;
            else if (wizardStep_ == WizardStep::Step3Privacy) {
                wizardStep_ = WizardStep::Step2Name;
                beginInput(InputField::NewGroupName);
            }
            return;
        }
        if (contains(wizardNextRect_, px, py)) {
            endInput();
            if (wizardStep_ == WizardStep::Step1Friends) {
                wizardStep_ = WizardStep::Step2Name;
                beginInput(InputField::NewGroupName);
            } else if (wizardStep_ == WizardStep::Step2Name) {
                wizardStep_ = WizardStep::Step3Privacy;
            } else if (wizardStep_ == WizardStep::Step3Privacy) {
                wizardTimer_ = 0.0f;
                wizardStep_ = WizardStep::Step4Loading;
            }
            return;
        }

        if (wizardStep_ == WizardStep::Step1Friends) {
            const size_t n = std::min<size_t>(6, friendsList_.size());
            for (size_t i = 0; i < n; ++i) {
                if (contains(wizardRowRects_[i], px, py)) {
                    if (i < wizardFriendChecks_.size()) {
                        wizardFriendChecks_[i] = !wizardFriendChecks_[i];
                    }
                    return;
                }
            }
        } else if (wizardStep_ == WizardStep::Step2Name) {
            if (contains(wizardNameRect_, px, py)) {
                beginInput(InputField::NewGroupName);
                return;
            }
        } else if (wizardStep_ == WizardStep::Step3Privacy) {
            if (contains(wizardPubRect_, px, py)) {
                draftGroupPublic_ = true;
                return;
            }
            if (contains(wizardPrivRect_, px, py)) {
                draftGroupPublic_ = false;
                return;
            }
        }
        return;
    }

    if (contains(tabFriendsRect_, px, py)) {
        topTab_ = TopTab::Friends;
        mobileChatActive_ = false;
        plusMenuOpen_ = false;
        pollModalOpen_ = false;
        membersModalOpen_ = false;
        return;
    }
    if (contains(tabGroupsRect_, px, py)) {
        topTab_ = TopTab::Groups;
        mobileChatActive_ = false;
        plusMenuOpen_ = false;
        pollModalOpen_ = false;
        membersModalOpen_ = false;
        return;
    }
    if (contains(searchIconRect_, px, py)) {
        searchFlashTimer_ = 0.20f;
        searchOpen_ = !searchOpen_;
        if (searchOpen_) {
            beginInput(InputField::UnifiedSearch);
            triggerRemoteSearch();
        } else {
            searchQuery_.clear();
            remoteUserHits_.clear();
            remoteGroupHits_.clear();
            endInput();
        }
        return;
    }
    if (searchOpen_ && contains(searchBarRect_, px, py)) {
        beginInput(InputField::UnifiedSearch);
        return;
    }

    if (searchOpen_ && !searchQuery_.empty()) {
        auto hits = computeSearchHits();
        const int hCount = std::min<int>(6, static_cast<int>(hits.size()));
        for (int i = 0; i < hCount; ++i) {
            if (contains(searchResultRects_[i], px, py)) {
                addOrOpenSearchHit(hits[i]);
                if (portraitLayout) {
                    mobileChatActive_ = true;
                }
                return;
            }
        }
    }

    if (topTab_ == TopTab::Groups && contains(leftCreateGroupRect_, px, py)) {
        wizardFriendChecks_.assign(friendsList_.size(), false);
        draftGroupName_ = "GUILD " + std::to_string(groupsList_.size() + 1);
        draftGroupPublic_ = true;
        wizardStep_ = WizardStep::Step1Friends;
        endInput();
        return;
    }

    const bool showLeftPane = !(portraitLayout && mobileChatActive_);
    if (showLeftPane && !(searchOpen_ && !searchQuery_.empty())) {
        if (topTab_ == TopTab::Friends) {
            const int n = std::min<int>(6, static_cast<int>(friendsList_.size()));
            for (int i = 0; i < n; ++i) {
                if (contains(leftItemRects_[i], px, py)) {
                    selectedFriendIdx_ = i;
                    plusMenuOpen_ = false;
                    pollModalOpen_ = false;
                    membersModalOpen_ = false;
                    if (portraitLayout) {
                        mobileChatActive_ = true;
                    }
                    return;
                }
            }
        } else {
            const int n = std::min<int>(6, static_cast<int>(groupsList_.size()));
            for (int i = 0; i < n; ++i) {
                if (contains(leftItemRects_[i], px, py)) {
                    selectedGroupIdx_ = i;
                    plusMenuOpen_ = false;
                    pollModalOpen_ = false;
                    membersModalOpen_ = false;
                    if (portraitLayout) {
                        mobileChatActive_ = true;
                    }
                    return;
                }
            }
        }
    }

    DirectThread* th = currentThread();
    if (th != nullptr && (!portraitLayout || mobileChatActive_)) {
        if (contains(chatHeaderRect_, px, py)) {
            membersModalOpen_ = !membersModalOpen_;
            return;
        }
        if (topTab_ == TopTab::Groups && contains(chatAddMemberRect_, px, py)) {
            addMemberToActiveGroup();
            return;
        }

        if (pollModalOpen_) {
            if (contains(pollBoxRect_, px, py)) {
                beginInput(InputField::PollQuestion);
                return;
            }
            if (contains(pollSubmitRect_, px, py)) {
                std::string q = draftPollQ_.empty() ? "TEAM VOTE?" : draftPollQ_;
                th->messages.push_back({true, accountName_, q, "[POLL]", true, q, 1, 0});
                pollModalOpen_ = false;
                beginInput(InputField::ChatMessage);
                return;
            }
        }

        if (plusMenuOpen_) {
            for (int op = 0; op < 4; ++op) {
                if (contains(plusOptionRects_[op], px, py)) {
                    addPlusAttachment(op);
                    return;
                }
            }
        }

        if (contains(chatInputRect_, px, py)) {
            plusMenuOpen_ = false;
            beginInput(InputField::ChatMessage);
            return;
        }
        if (contains(chatPlusRect_, px, py)) {
            pollModalOpen_ = false;
            plusMenuOpen_ = !plusMenuOpen_;
            return;
        }
        if (contains(chatSendRect_, px, py)) {
            sendTextMessage();
            return;
        }

        for (auto& m : th->messages) {
            if (m.isPoll) {
                m.votesA += 1;
                return;
            }
        }
    }

    endInput();
}

void SocialPanel::drawMagnifierIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btnRect,
    const glm::vec4& glassCol,
    const glm::vec4& handleCol
) const {
    const float cx = btnRect.x + btnRect.w * 0.44f;
    const float cy = btnRect.y + btnRect.h * 0.44f;
    const float scale = std::clamp(std::min(btnRect.w, btnRect.h) / 40.0f, 1.0f, 2.4f);
    const float r = 7.0f * scale;
    const float p = 2.0f * scale;

    drawDitherQuad(uiShader, screenW, screenH, cx - r + p, cy - r - p, (r - p) * 2.0f, p, glassCol, glassCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, cx - r + p, cy + r, (r - p) * 2.0f, p, glassCol, glassCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, cx - r - p, cy - r + p, p, (r - p) * 2.0f, glassCol, glassCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, cx + r, cy - r + p, p, (r - p) * 2.0f, glassCol, glassCol * 0.85f);

    drawDitherQuad(uiShader, screenW, screenH, cx - r, cy - r, p, p, glassCol, glassCol);
    drawDitherQuad(uiShader, screenW, screenH, cx + r - p, cy - r, p, p, glassCol, glassCol);
    drawDitherQuad(uiShader, screenW, screenH, cx - r, cy + r - p, p, p, glassCol, glassCol);
    drawDitherQuad(uiShader, screenW, screenH, cx + r - p, cy + r - p, p, p, glassCol, glassCol);

    const float hx0 = cx + r * 0.55f;
    const float hy0 = cy + r * 0.55f;
    for (int s = 0; s < 4; ++s) {
        float fs = static_cast<float>(s);
        drawDitherQuad(uiShader, screenW, screenH,
                       hx0 + fs * 2.2f * scale, hy0 + fs * 2.2f * scale,
                       3.0f * scale, 3.0f * scale, handleCol, handleCol * 0.8f);
    }
}

void SocialPanel::drawDitherQuad(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float x,
    float y,
    float w,
    float h,
    const glm::vec4& colA,
    const glm::vec4& colB
) const {
    if (quadVao_ == 0 || ditherTex_ == 0 || w <= 0.0f || h <= 0.0f) return;

    const bool samePair =
        (std::abs(colA.r - cachedDitherA_.r) < 0.002f &&
         std::abs(colA.g - cachedDitherA_.g) < 0.002f &&
         std::abs(colA.b - cachedDitherA_.b) < 0.002f &&
         std::abs(colA.a - cachedDitherA_.a) < 0.002f &&
         std::abs(colB.r - cachedDitherB_.r) < 0.002f &&
         std::abs(colB.g - cachedDitherB_.g) < 0.002f &&
         std::abs(colB.b - cachedDitherB_.b) < 0.002f &&
         std::abs(colB.a - cachedDitherB_.a) < 0.002f);

    if (!samePair) {
        auto pack = [](const glm::vec4& c) {
            return std::array<uint8_t, 4>{
                static_cast<uint8_t>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f),
                static_cast<uint8_t>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f),
                static_cast<uint8_t>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f),
                static_cast<uint8_t>(std::clamp(c.a, 0.0f, 1.0f) * 255.0f)
            };
        };
        auto pA = pack(colA);
        auto pB = pack(colB);
        const uint8_t tex2x2[16] = {
            pA[0], pA[1], pA[2], pA[3],   pB[0], pB[1], pB[2], pB[3],
            pB[0], pB[1], pB[2], pB[3],   pA[0], pA[1], pA[2], pA[3]
        };
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ditherTex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex2x2);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        cachedDitherA_ = colA;
        cachedDitherB_ = colB;
    }

    float repU = std::max(1.0f, w * 0.5f);
    float repV = std::max(1.0f, h * 0.5f);

    uiShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ditherTex_);
    uiShader.setInt("uAtlas", 0);
    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uUVRect", 0.0f, 0.0f, repU, repV);
    uiShader.setVec4("uColor", 1.0f, 1.0f, 1.0f, 1.0f);
    uiShader.setInt("uUseTexture", 1);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void SocialPanel::drawDitherBox(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& fillA,
    const glm::vec4& fillB,
    const glm::vec4& borderCol,
    float borderPx
) const {
    if (r.w <= 1.0f || r.h <= 1.0f) return;
    drawDitherQuad(uiShader, screenW, screenH, r.x, r.y, r.w, r.h, fillA, fillB);
    drawDitherQuad(uiShader, screenW, screenH, r.x, r.y, r.w, borderPx, borderCol, borderCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, r.x, r.y + r.h - borderPx, r.w, borderPx, borderCol, borderCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, r.x, r.y, borderPx, r.h, borderCol, borderCol * 0.85f);
    drawDitherQuad(uiShader, screenW, screenH, r.x + r.w - borderPx, r.y, borderPx, r.h, borderCol, borderCol * 0.85f);
}

void SocialPanel::drawTextClipped(
    ShaderProgram& uiShader,
    PixelFont& font,
    int screenW,
    int screenH,
    const std::string& text,
    float x,
    float y,
    float scale,
    const glm::vec4& color,
    float maxWidth
) const {
    if (text.empty()) return;
    float s = scale;
    if (maxWidth > 10.0f) {
        float w = font.measureTextWidth(text, s);
        if (w > maxWidth) {
            s = std::max(1.2f, s * (maxWidth / w));
        }
    }
    font.drawText(uiShader, screenW, screenH, text, x, y, s, color);
}

void SocialPanel::renderTopRightBadge(
    ShaderProgram& uiShader,
    PixelFont& font,
    int screenW,
    int screenH
) const {
    if (!loggedIn_ || accountName_.empty() || screenW <= 0 || screenH <= 0) return;
    const float fw = static_cast<float>(screenW);
    const std::string& tag = accountName_;
    const float sc = 2.0f;
    const float tw = font.measureTextWidth(tag, sc);
    const float th = font.lineHeight(sc);
    const float bw = std::max(120.0f, tw + 24.0f);
    const float bh = std::max(34.0f, th + 12.0f);
    RectF badge{fw - bw - 14.0f, 12.0f, bw, bh};

    drawDitherBox(uiShader, screenW, screenH, badge,
                  glm::vec4(0.10f, 0.24f, 0.46f, 0.96f),
                  glm::vec4(0.18f, 0.42f, 0.68f, 0.96f),
                  glm::vec4(0.32f, 0.92f, 0.86f, 1.0f), 2.0f);
    font.drawText(uiShader, screenW, screenH, tag,
                  badge.x + (badge.w - tw) * 0.5f,
                  badge.y + (badge.h - th) * 0.5f,
                  sc, glm::vec4(0.88f, 0.99f, 1.0f, 1.0f));
}

void SocialPanel::render(
    ShaderProgram& uiShader,
    PixelFont& font,
    int screenW,
    int screenH,
    UiLanguage lang
) const {
    if (!open_ || screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    const bool isAr = (lang == UiLanguage::AR);
    const float fw = static_cast<float>(screenW);
    const float fh = static_cast<float>(screenH);
    const bool portraitLayout = (screenH > screenW);
    const float pScale = portraitLayout ? std::clamp(fw / 420.0f, 1.8f, 3.0f) : 1.0f;
    const float borderPx = portraitLayout ? std::max(2.0f, 2.0f * pScale * 0.75f) : 2.0f;

    const float padX = portraitLayout ? (12.0f * pScale) : 14.0f;
    const float topY = portraitLayout ? (12.0f * pScale) : 14.0f;
    const float topH = portraitLayout ? (48.0f * pScale) : 40.0f;

    drawDitherQuad(uiShader, screenW, screenH, 0.0f, 0.0f, fw, fh * 0.5f,
                   glm::vec4(0.06f, 0.11f, 0.28f, 1.0f),
                   glm::vec4(0.11f, 0.22f, 0.44f, 1.0f));
    drawDitherQuad(uiShader, screenW, screenH, 0.0f, fh * 0.5f, fw, fh * 0.5f,
                   glm::vec4(0.14f, 0.12f, 0.36f, 1.0f),
                   glm::vec4(0.24f, 0.14f, 0.46f, 1.0f));

    const float closeW = portraitLayout ? (48.0f * pScale) : 40.0f;
    closePageRect_ = portraitLayout
        ? RectF{fw - padX - closeW, topY, closeW, topH}
        : RectF{fw - 54.0f, 14.0f, 40.0f, 40.0f};
    drawDitherBox(uiShader, screenW, screenH, closePageRect_,
                  glm::vec4(0.58f, 0.14f, 0.34f, 1.0f),
                  glm::vec4(0.78f, 0.22f, 0.42f, 1.0f),
                  glm::vec4(0.98f, 0.62f, 0.82f, 1.0f), borderPx);
    drawCenteredButtonLabel(font, uiShader, screenW, screenH, "X",
                            closePageRect_.x, closePageRect_.y,
                            closePageRect_.w, closePageRect_.h,
                            glm::vec4(1.0f, 0.96f, 0.98f, 1.0f),
                            1.0f, portraitLayout ? 6.0f : 4.0f);

    if (!loggedIn_) {
        const float boxW = portraitLayout ? (fw * 0.88f) : std::min(460.0f, fw - 64.0f);
        const float bx = (fw - boxW) * 0.5f;
        const float gap = portraitLayout ? (12.0f * pScale) : 10.0f;
        const float halfW = (boxW - gap) * 0.5f;
        const float tabH = portraitLayout ? (48.0f * pScale) : 38.0f;
        const float fieldH = portraitLayout ? (48.0f * pScale) : 42.0f;
        const float submitH = portraitLayout ? (50.0f * pScale) : 46.0f;

        authTabLoginRect_  = {bx, fh * 0.20f, halfW, tabH};
        authTabCreateRect_ = {bx + halfW + gap, fh * 0.20f, halfW, tabH};

        drawDitherBox(uiShader, screenW, screenH, authTabLoginRect_,
                      authMode_ == AuthMode::Login ? glm::vec4(0.14f, 0.54f, 0.72f, 1.0f) : glm::vec4(0.08f, 0.16f, 0.34f, 1.0f),
                      authMode_ == AuthMode::Login ? glm::vec4(0.24f, 0.74f, 0.86f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                      glm::vec4(0.58f, 0.98f, 0.94f, 1.0f), borderPx);
        const std::string lTxt = isAr ? "تسجيل دخول" : "LOGIN";
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, lTxt,
                                authTabLoginRect_.x, authTabLoginRect_.y,
                                authTabLoginRect_.w, authTabLoginRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);

        drawDitherBox(uiShader, screenW, screenH, authTabCreateRect_,
                      authMode_ == AuthMode::CreateAccount ? glm::vec4(0.44f, 0.20f, 0.72f, 1.0f) : glm::vec4(0.08f, 0.16f, 0.34f, 1.0f),
                      authMode_ == AuthMode::CreateAccount ? glm::vec4(0.64f, 0.32f, 0.88f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                      glm::vec4(0.88f, 0.68f, 1.0f, 1.0f), borderPx);
        const std::string cTxt = isAr ? "انشاء حساب" : "CREATE ACCOUNT";
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, cTxt,
                                authTabCreateRect_.x, authTabCreateRect_.y,
                                authTabCreateRect_.w, authTabCreateRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);

        const float userY = authTabLoginRect_.y + tabH + (portraitLayout ? (24.0f * pScale) : 28.0f);
        const float passY = userY + fieldH + (portraitLayout ? (16.0f * pScale) : 16.0f);
        authUserRect_ = {bx, userY, boxW, fieldH};
        authPassRect_ = {bx, passY, boxW, fieldH};

        const float inputScale = portraitLayout ? (1.8f * pScale * 0.65f) : 1.8f;
        const float inputTextY = portraitLayout ? (12.0f * pScale * 0.55f) : 10.0f;

        drawDitherBox(uiShader, screenW, screenH, authUserRect_,
                      glm::vec4(0.09f, 0.20f, 0.38f, 1.0f), glm::vec4(0.15f, 0.30f, 0.52f, 1.0f),
                      activeInput_ == InputField::AuthUsername ? glm::vec4(0.56f, 0.98f, 0.92f, 1.0f) : glm::vec4(0.36f, 0.80f, 0.94f, 1.0f), borderPx);
        std::string uDisp = authUserInput_.empty()
            ? (isAr ? "اسم الحساب..." : "ACCOUNT NAME...")
            : (authUserInput_ + (activeInput_ == InputField::AuthUsername ? "_" : ""));
        drawTextClipped(uiShader, font, screenW, screenH, uDisp,
                        authUserRect_.x + (portraitLayout ? 8.0f * pScale : 12.0f),
                        authUserRect_.y + inputTextY, inputScale,
                        authUserInput_.empty() ? glm::vec4(0.65f, 0.80f, 0.96f, 1.0f) : glm::vec4(1.0f),
                        authUserRect_.w - (portraitLayout ? 16.0f * pScale : 24.0f));

        drawDitherBox(uiShader, screenW, screenH, authPassRect_,
                      glm::vec4(0.09f, 0.20f, 0.38f, 1.0f), glm::vec4(0.15f, 0.30f, 0.52f, 1.0f),
                      activeInput_ == InputField::AuthPassword ? glm::vec4(0.56f, 0.98f, 0.92f, 1.0f) : glm::vec4(0.36f, 0.80f, 0.94f, 1.0f), borderPx);
        std::string maskedPass(authPassInput_.size(), '*');
        std::string pDisp = maskedPass.empty()
            ? (isAr ? "كلمة المرور (8+ احرف)..." : "PASSWORD (MIN 8 CHARS)...")
            : (maskedPass + (activeInput_ == InputField::AuthPassword ? "_" : ""));
        drawTextClipped(uiShader, font, screenW, screenH, pDisp,
                        authPassRect_.x + (portraitLayout ? 8.0f * pScale : 12.0f),
                        authPassRect_.y + inputTextY, inputScale,
                        maskedPass.empty() ? glm::vec4(0.65f, 0.80f, 0.96f, 1.0f) : glm::vec4(1.0f),
                        authPassRect_.w - (portraitLayout ? 16.0f * pScale : 24.0f));

        const float statusY = passY + fieldH + (portraitLayout ? (12.0f * pScale) : 12.0f);
        if (!authStatusMsg_.empty()) {
            drawTextClipped(uiShader, font, screenW, screenH, authStatusMsg_,
                            bx, statusY, portraitLayout ? (1.6f * pScale * 0.65f) : 1.6f,
                            glm::vec4(1.0f, 0.58f, 0.66f, 1.0f), boxW);
        }

        const float submitY = statusY + (portraitLayout ? (28.0f * pScale) : 34.0f);
        authSubmitRect_ = {bx + boxW * 0.14f, submitY, boxW * 0.72f, submitH};
        drawDitherBox(uiShader, screenW, screenH, authSubmitRect_,
                      glm::vec4(0.12f, 0.52f, 0.62f, 1.0f), glm::vec4(0.22f, 0.34f, 0.72f, 1.0f),
                      glm::vec4(0.62f, 0.98f, 0.94f, 1.0f), borderPx);
        const std::string subTxt = (authMode_ == AuthMode::CreateAccount)
            ? (isAr ? "انشاء ودخول" : "CREATE & ENTER")
            : (isAr ? "دخول" : "ENTER");
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, subTxt,
                                authSubmitRect_.x, authSubmitRect_.y,
                                authSubmitRect_.w, authSubmitRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 6.0f : 4.0f);
        return;
    }

    const std::string logoutLabel = isAr ? "خروج" : "LOGOUT";
    const std::string& acctLabel = accountName_;

    const float tabGap = portraitLayout ? (8.0f * pScale) : 6.0f;
    const float searchW = portraitLayout ? (48.0f * pScale) : 42.0f;

    if (portraitLayout) {
        const float topAvailW = (closePageRect_.x - (8.0f * pScale)) - padX - searchW - (tabGap * 2.0f);
        const float tabW = std::max(60.0f, topAvailW * 0.5f);

        tabFriendsRect_ = {padX, topY, tabW, topH};
        tabGroupsRect_  = {tabFriendsRect_.x + tabFriendsRect_.w + tabGap, topY, tabW, topH};
        searchIconRect_ = {tabGroupsRect_.x + tabGroupsRect_.w + tabGap, topY, searchW, topH};

        const float searchStartX = padX;
        const float searchAvailW = (closePageRect_.x - (8.0f * pScale)) - searchStartX;
        if (searchOpen_ && searchAvailW >= 80.0f) {
            searchBarRect_ = {searchStartX, topY, searchAvailW, topH};
        } else {
            searchBarRect_ = {0.0f, 0.0f, 0.0f, 0.0f};
        }
    } else {
        const float logoutW = std::max(78.0f, font.measureTextWidth(logoutLabel, 1.5f) + 18.0f);
        logoutBtnRect_ = {closePageRect_.x - logoutW - 8.0f, topY, logoutW, topH};

        const float badgeW = std::max(106.0f, font.measureTextWidth(acctLabel, 1.7f) + 20.0f);
        accountBadgeRect_ = {logoutBtnRect_.x - badgeW - 8.0f, topY, badgeW, topH};

        const bool compactTop = (fw < 860.0f);
        const float tabW = compactTop ? 94.0f : 122.0f;
        tabFriendsRect_ = {14.0f, topY, tabW, topH};
        tabGroupsRect_  = {tabFriendsRect_.x + tabFriendsRect_.w + tabGap, topY, tabW, topH};
        searchIconRect_ = {tabGroupsRect_.x + tabGroupsRect_.w + tabGap, topY, searchW, topH};

        const float searchStartX = searchIconRect_.x + searchIconRect_.w + 6.0f;
        const float searchAvailW = accountBadgeRect_.x - 8.0f - searchStartX;
        if (searchOpen_ && searchAvailW >= 80.0f) {
            searchBarRect_ = {searchStartX, topY, searchAvailW, topH};
        } else {
            searchBarRect_ = {0.0f, 0.0f, 0.0f, 0.0f};
        }
    }

    if (!searchOpen_ || searchBarRect_.w < 80.0f) {
        drawDitherBox(uiShader, screenW, screenH, tabFriendsRect_,
                      topTab_ == TopTab::Friends ? glm::vec4(0.14f, 0.54f, 0.72f, 1.0f) : glm::vec4(0.08f, 0.16f, 0.34f, 1.0f),
                      topTab_ == TopTab::Friends ? glm::vec4(0.24f, 0.74f, 0.86f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                      topTab_ == TopTab::Friends ? glm::vec4(0.58f, 0.98f, 0.94f, 1.0f) : glm::vec4(0.46f, 0.58f, 0.86f, 1.0f), borderPx);
        const std::string fTxt = isAr ? "الاصدقاء" : "FRIENDS";
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, fTxt,
                                tabFriendsRect_.x, tabFriendsRect_.y,
                                tabFriendsRect_.w, tabFriendsRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);

        drawDitherBox(uiShader, screenW, screenH, tabGroupsRect_,
                      topTab_ == TopTab::Groups ? glm::vec4(0.44f, 0.20f, 0.72f, 1.0f) : glm::vec4(0.08f, 0.16f, 0.34f, 1.0f),
                      topTab_ == TopTab::Groups ? glm::vec4(0.64f, 0.32f, 0.88f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                      topTab_ == TopTab::Groups ? glm::vec4(0.88f, 0.68f, 1.0f, 1.0f) : glm::vec4(0.46f, 0.58f, 0.86f, 1.0f), borderPx);
        const std::string gTxt = isAr ? "المجموعات" : "GROUPS";
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, gTxt,
                                tabGroupsRect_.x, tabGroupsRect_.y,
                                tabGroupsRect_.w, tabGroupsRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);

        const bool flashing = (searchFlashTimer_ > 0.0f);
        drawDitherBox(uiShader, screenW, screenH, searchIconRect_,
                      flashing ? glm::vec4(0.26f, 0.82f, 0.88f, 1.0f) : glm::vec4(0.10f, 0.22f, 0.42f, 1.0f),
                      flashing ? glm::vec4(0.44f, 0.96f, 0.94f, 1.0f) : glm::vec4(0.18f, 0.34f, 0.58f, 1.0f),
                      flashing ? glm::vec4(0.92f, 1.0f, 0.98f, 1.0f) : glm::vec4(0.52f, 0.96f, 0.92f, 1.0f), borderPx);
        drawMagnifierIcon(uiShader, screenW, screenH, searchIconRect_,
                          glm::vec4(0.88f, 1.0f, 0.98f, 1.0f),
                          glm::vec4(0.56f, 0.94f, 0.90f, 1.0f));
    }

    if (searchOpen_ && searchBarRect_.w >= 80.0f) {
        drawDitherBox(uiShader, screenW, screenH, searchBarRect_,
                      glm::vec4(0.08f, 0.18f, 0.38f, 1.0f),
                      glm::vec4(0.14f, 0.28f, 0.52f, 1.0f),
                      glm::vec4(0.46f, 0.95f, 0.90f, 1.0f), borderPx);
        std::string sDisp = searchQuery_.empty()
            ? (isAr ? "بحث..." : "SEARCH...")
            : (searchQuery_ + (activeInput_ == InputField::UnifiedSearch ? "_" : ""));
        drawTextClipped(uiShader, font, screenW, screenH, sDisp,
                        searchBarRect_.x + (portraitLayout ? 8.0f * pScale : 8.0f),
                        searchBarRect_.y + (portraitLayout ? 10.0f * pScale * 0.55f : 10.0f),
                        portraitLayout ? (1.6f * pScale * 0.65f) : 1.6f,
                        searchQuery_.empty() ? glm::vec4(0.66f, 0.80f, 0.96f, 1.0f) : glm::vec4(1.0f),
                        searchBarRect_.w - (portraitLayout ? 16.0f * pScale : 16.0f));
    }

    const float bottomBarH = portraitLayout ? (46.0f * pScale) : 0.0f;
    const float bottomMargin = portraitLayout ? (22.0f * pScale) : 0.0f;
    const float bottomBarY = portraitLayout ? (fh - bottomMargin - bottomBarH) : topY;

    if (portraitLayout && !mobileChatActive_) {
        const float barGap = 10.0f * pScale;
        const float barW = fw - padX * 2.0f;
        const float logoutW = std::max(90.0f * pScale, barW * 0.34f);
        const float badgeW = std::max(90.0f * pScale, barW - logoutW - barGap);
        accountBadgeRect_ = {padX, bottomBarY, badgeW, bottomBarH};
        logoutBtnRect_    = {accountBadgeRect_.x + accountBadgeRect_.w + barGap, bottomBarY, logoutW, bottomBarH};
    } else if (!portraitLayout) {
        drawDitherBox(uiShader, screenW, screenH, accountBadgeRect_,
                      glm::vec4(0.12f, 0.26f, 0.52f, 1.0f),
                      glm::vec4(0.22f, 0.44f, 0.74f, 1.0f),
                      glm::vec4(0.48f, 0.92f, 0.96f, 1.0f), borderPx);
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, acctLabel,
                                accountBadgeRect_.x, accountBadgeRect_.y,
                                accountBadgeRect_.w, accountBadgeRect_.h,
                                glm::vec4(0.92f, 0.99f, 1.0f, 1.0f));

        drawDitherBox(uiShader, screenW, screenH, logoutBtnRect_,
                      glm::vec4(0.36f, 0.14f, 0.46f, 1.0f),
                      glm::vec4(0.54f, 0.18f, 0.52f, 1.0f),
                      glm::vec4(0.95f, 0.64f, 0.88f, 1.0f), borderPx);
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, logoutLabel,
                                logoutBtnRect_.x, logoutBtnRect_.y,
                                logoutBtnRect_.w, logoutBtnRect_.h,
                                glm::vec4(1.0f, 0.92f, 0.96f, 1.0f));
    }

    const float bodyTop = topY + topH + (portraitLayout ? (10.0f * pScale) : 12.0f);
    const float bodyBottom = portraitLayout
        ? (mobileChatActive_ ? (fh - (14.0f * pScale)) : (bottomBarY - (10.0f * pScale)))
        : (fh - 16.0f);
    const float bodyH = std::max(120.0f, bodyBottom - bodyTop);
    const float leftW = portraitLayout
        ? std::max(160.0f, fw - padX * 2.0f)
        : std::clamp(fw * 0.35f, 220.0f, fw - 40.0f);
    RectF leftPane{padX, bodyTop, leftW, bodyH};

    const bool showLeftPane = !(portraitLayout && mobileChatActive_);
    if (showLeftPane) {
        drawDitherBox(uiShader, screenW, screenH, leftPane,
                      glm::vec4(0.07f, 0.14f, 0.32f, 1.0f),
                      glm::vec4(0.13f, 0.18f, 0.42f, 1.0f),
                      glm::vec4(0.42f, 0.82f, 0.98f, 1.0f), borderPx);

        if (wizardStep_ != WizardStep::None) {
            const float pad = portraitLayout ? (10.0f * pScale) : 12.0f;
            const float ix = leftPane.x + pad;
            const float iw = leftPane.w - pad * 2.0f;
            const float wizBtnH = portraitLayout ? (44.0f * pScale) : 34.0f;
            wizardBackRect_ = {ix, leftPane.y + leftPane.h - wizBtnH - pad, iw * 0.44f, wizBtnH};
            wizardNextRect_ = {ix + iw * 0.52f, leftPane.y + leftPane.h - wizBtnH - pad, iw * 0.48f, wizBtnH};

            if (wizardStep_ == WizardStep::Step4Loading) {
                const std::string cLbl = isAr ? "انشاء المجموعة" : "CREATING";
                font.drawText(uiShader, screenW, screenH, cLbl,
                              ix + (iw - font.measureTextWidth(cLbl, 1.9f * pScale * 0.65f)) * 0.5f,
                              leftPane.y + leftPane.h * 0.42f, 1.9f * (portraitLayout ? pScale * 0.65f : 1.0f),
                              glm::vec4(0.45f, 0.98f, 0.92f, 1.0f));
                for (int d = 0; d < 3; ++d) {
                    float bob = std::sin(wizardTimer_ * 7.0f - static_cast<float>(d) * 0.9f) * (6.0f * pScale);
                    drawDitherQuad(uiShader, screenW, screenH,
                                   ix + iw * 0.5f - (24.0f * pScale) + static_cast<float>(d) * (20.0f * pScale),
                                   leftPane.y + leftPane.h * 0.52f + bob,
                                   9.0f * pScale, 9.0f * pScale,
                                   glm::vec4(0.36f, 0.95f, 0.88f, 1.0f),
                                   glm::vec4(0.76f, 0.44f, 0.96f, 1.0f));
                }
                return;
            }

            drawDitherBox(uiShader, screenW, screenH, wizardBackRect_,
                          glm::vec4(0.24f, 0.14f, 0.44f, 1.0f), glm::vec4(0.36f, 0.18f, 0.56f, 1.0f),
                          glm::vec4(0.82f, 0.72f, 1.0f, 1.0f), borderPx);
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, isAr ? "رجوع" : "BACK",
                                    wizardBackRect_.x, wizardBackRect_.y, wizardBackRect_.w, wizardBackRect_.h,
                                    glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);

            const char* nxt = (wizardStep_ == WizardStep::Step3Privacy)
                ? (isAr ? "انشاء" : "DONE")
                : (isAr ? "التالي" : "NEXT");
            drawDitherBox(uiShader, screenW, screenH, wizardNextRect_,
                          glm::vec4(0.12f, 0.54f, 0.64f, 1.0f), glm::vec4(0.18f, 0.72f, 0.78f, 1.0f),
                          glm::vec4(0.62f, 0.98f, 0.94f, 1.0f), borderPx);
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, nxt,
                                    wizardNextRect_.x, wizardNextRect_.y, wizardNextRect_.w, wizardNextRect_.h,
                                    glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);

            const float wizTitleScale = portraitLayout ? (1.7f * pScale * 0.65f) : 1.7f;
            if (wizardStep_ == WizardStep::Step1Friends) {
                font.drawText(uiShader, screenW, screenH, isAr ? "1. اختر الاصدقاء" : "1. INVITE FRIENDS",
                              ix, leftPane.y + pad, wizTitleScale, glm::vec4(0.45f, 0.98f, 0.92f, 1.0f));
                const int cnt = std::min<int>(6, static_cast<int>(friendsList_.size()));
                const float rowH = portraitLayout ? (44.0f * pScale) : 30.0f;
                const float rowStep = portraitLayout ? (52.0f * pScale) : 36.0f;
                for (int i = 0; i < cnt; ++i) {
                    wizardRowRects_[i] = {ix, leftPane.y + pad + (24.0f * pScale) + static_cast<float>(i) * rowStep, iw, rowH};
                    bool chk = (i < static_cast<int>(wizardFriendChecks_.size())) && wizardFriendChecks_[i];
                    drawDitherBox(uiShader, screenW, screenH, wizardRowRects_[i],
                                  chk ? glm::vec4(0.12f, 0.48f, 0.58f, 1.0f) : glm::vec4(0.09f, 0.18f, 0.38f, 1.0f),
                                  chk ? glm::vec4(0.20f, 0.68f, 0.74f, 1.0f) : glm::vec4(0.15f, 0.26f, 0.50f, 1.0f),
                                  glm::vec4(0.56f, 0.92f, 0.96f, 1.0f), borderPx);
                    drawTextClipped(uiShader, font, screenW, screenH,
                                    (chk ? "[X] " : "[ ] ") + friendsList_[i].peerName,
                                    wizardRowRects_[i].x + (8.0f * pScale),
                                    wizardRowRects_[i].y + rowH * 0.26f,
                                    portraitLayout ? (1.6f * pScale * 0.65f) : 1.6f,
                                    glm::vec4(1.0f), iw - (16.0f * pScale));
                }
            } else if (wizardStep_ == WizardStep::Step2Name) {
                font.drawText(uiShader, screenW, screenH, isAr ? "2. اسم المجموعة" : "2. GROUP NAME",
                              ix, leftPane.y + pad, wizTitleScale, glm::vec4(0.45f, 0.98f, 0.92f, 1.0f));
                const float nameH = portraitLayout ? (48.0f * pScale) : 40.0f;
                wizardNameRect_ = {ix, leftPane.y + (48.0f * pScale), iw, nameH};
                drawDitherBox(uiShader, screenW, screenH, wizardNameRect_,
                              glm::vec4(0.10f, 0.22f, 0.44f, 1.0f), glm::vec4(0.18f, 0.34f, 0.62f, 1.0f),
                              glm::vec4(0.56f, 0.96f, 0.92f, 1.0f), borderPx);
                drawTextClipped(uiShader, font, screenW, screenH,
                                draftGroupName_ + (activeInput_ == InputField::NewGroupName ? "_" : ""),
                                wizardNameRect_.x + (10.0f * pScale),
                                wizardNameRect_.y + nameH * 0.25f,
                                portraitLayout ? (1.7f * pScale * 0.65f) : 1.7f,
                                glm::vec4(1.0f), iw - (20.0f * pScale));
            } else {
                font.drawText(uiShader, screenW, screenH, isAr ? "3. نوع المجموعة" : "3. PRIVACY",
                              ix, leftPane.y + pad, wizTitleScale, glm::vec4(0.45f, 0.98f, 0.92f, 1.0f));
                const float privH = portraitLayout ? (48.0f * pScale) : 38.0f;
                wizardPubRect_  = {ix, leftPane.y + (48.0f * pScale), iw, privH};
                wizardPrivRect_ = {ix, wizardPubRect_.y + privH + (10.0f * pScale), iw, privH};
                drawDitherBox(uiShader, screenW, screenH, wizardPubRect_,
                              draftGroupPublic_ ? glm::vec4(0.12f, 0.56f, 0.66f, 1.0f) : glm::vec4(0.09f, 0.16f, 0.34f, 1.0f),
                              draftGroupPublic_ ? glm::vec4(0.22f, 0.76f, 0.82f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                              glm::vec4(0.56f, 0.98f, 0.94f, 1.0f), borderPx);
                drawCenteredButtonLabel(font, uiShader, screenW, screenH, isAr ? "عامة PUBLIC" : "PUBLIC",
                                        wizardPubRect_.x, wizardPubRect_.y, wizardPubRect_.w, wizardPubRect_.h,
                                        glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);

                drawDitherBox(uiShader, screenW, screenH, wizardPrivRect_,
                              !draftGroupPublic_ ? glm::vec4(0.46f, 0.20f, 0.76f, 1.0f) : glm::vec4(0.09f, 0.16f, 0.34f, 1.0f),
                              !draftGroupPublic_ ? glm::vec4(0.66f, 0.34f, 0.92f, 1.0f) : glm::vec4(0.14f, 0.24f, 0.46f, 1.0f),
                              glm::vec4(0.88f, 0.68f, 1.0f, 1.0f), borderPx);
                drawCenteredButtonLabel(font, uiShader, screenW, screenH, isAr ? "خاصة PRIVATE" : "PRIVATE",
                                        wizardPrivRect_.x, wizardPrivRect_.y, wizardPrivRect_.w, wizardPrivRect_.h,
                                        glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);
            }
            return;
        }

        const float listPad = portraitLayout ? (10.0f * pScale) : 12.0f;
        float listStartY = leftPane.y + listPad;
        if (topTab_ == TopTab::Groups) {
            const float createH = portraitLayout ? (48.0f * pScale) : 34.0f;
            leftCreateGroupRect_ = {leftPane.x + listPad, listStartY, leftPane.w - listPad * 2.0f, createH};
            drawDitherBox(uiShader, screenW, screenH, leftCreateGroupRect_,
                          glm::vec4(0.38f, 0.18f, 0.68f, 1.0f),
                          glm::vec4(0.16f, 0.48f, 0.72f, 1.0f),
                          glm::vec4(0.76f, 0.92f, 1.00f, 1.0f), borderPx);
            const std::string cBtn = isAr ? "+ مجموعة جديدة" : "+ NEW GROUP";
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, cBtn,
                                    leftCreateGroupRect_.x, leftCreateGroupRect_.y,
                                    leftCreateGroupRect_.w, leftCreateGroupRect_.h,
                                    glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);
            listStartY += createH + (portraitLayout ? (10.0f * pScale) : 10.0f);
        }

        const float cardH = portraitLayout ? (54.0f * pScale) : 36.0f;
        const float cardStep = portraitLayout ? (cardH + 10.0f * pScale) : 42.0f;
        const float cardScale = portraitLayout ? (1.7f * pScale * 0.65f) : 1.7f;

        if (searchOpen_ && !searchQuery_.empty()) {
            auto hits = computeSearchHits();
            if (hits.empty()) {
                const std::string emptyLbl = isAr ? "فارغ" : "EMPTY";
                const float ew = font.measureTextWidth(emptyLbl, 2.2f);
                const float eh = font.lineHeight(2.2f);
                font.drawText(uiShader, screenW, screenH, emptyLbl,
                              leftPane.x + (leftPane.w - ew) * 0.5f,
                              listStartY + ((leftPane.y + leftPane.h - listStartY) - eh) * 0.5f,
                              2.2f, glm::vec4(0.68f, 0.84f, 1.00f, 1.0f));
            } else {
                const int drawH = std::min<int>(6, static_cast<int>(hits.size()));
                for (int i = 0; i < drawH; ++i) {
                    searchResultRects_[i] = {
                        leftPane.x + listPad,
                        listStartY + static_cast<float>(i) * cardStep,
                        leftPane.w - listPad * 2.0f,
                        cardH
                    };
                    drawDitherBox(uiShader, screenW, screenH, searchResultRects_[i],
                                  glm::vec4(0.14f, 0.24f, 0.54f, 1.0f),
                                  glm::vec4(0.28f, 0.18f, 0.62f, 1.0f),
                                  glm::vec4(0.64f, 0.98f, 0.94f, 1.0f), borderPx);
                    std::string label = hits[i].label + (hits[i].isGroup ? " [GROUP]" : " [USER]");
                    const float textH = font.lineHeight(cardScale);
                    drawTextClipped(uiShader, font, screenW, screenH, label,
                                    searchResultRects_[i].x + (12.0f * pScale),
                                    searchResultRects_[i].y + (cardH - textH) * 0.5f,
                                    cardScale, glm::vec4(1.0f),
                                    searchResultRects_[i].w - (24.0f * pScale));
                }
            }
        } else {
            const int count = (topTab_ == TopTab::Friends)
                ? static_cast<int>(friendsList_.size())
                : static_cast<int>(groupsList_.size());

            if (count == 0) {
                const std::string emptyLbl = isAr ? "فارغ" : "EMPTY";
                const float ew = font.measureTextWidth(emptyLbl, 2.2f);
                const float eh = font.lineHeight(2.2f);
                font.drawText(uiShader, screenW, screenH, emptyLbl,
                              leftPane.x + (leftPane.w - ew) * 0.5f,
                              listStartY + ((leftPane.y + leftPane.h - listStartY) - eh) * 0.5f,
                              2.2f, glm::vec4(0.68f, 0.84f, 1.00f, 1.0f));
            } else {
                const int drawN = std::min<int>(6, count);
                for (int i = 0; i < drawN; ++i) {
                    leftItemRects_[i] = {
                        leftPane.x + listPad,
                        listStartY + static_cast<float>(i) * cardStep,
                        leftPane.w - listPad * 2.0f,
                        cardH
                    };
                    bool active = (topTab_ == TopTab::Friends) ? (i == selectedFriendIdx_) : (i == selectedGroupIdx_);
                    drawDitherBox(uiShader, screenW, screenH, leftItemRects_[i],
                                  active ? glm::vec4(0.14f, 0.52f, 0.68f, 1.0f) : glm::vec4(0.09f, 0.18f, 0.38f, 1.0f),
                                  active ? glm::vec4(0.24f, 0.72f, 0.84f, 1.0f) : glm::vec4(0.16f, 0.26f, 0.50f, 1.0f),
                                  active ? glm::vec4(0.64f, 0.98f, 0.94f, 1.0f) : glm::vec4(0.46f, 0.64f, 0.92f, 1.0f), borderPx);

                    const std::string& label = (topTab_ == TopTab::Friends)
                        ? friendsList_[i].peerName
                        : (groupsList_[i].peerName + " (" + std::to_string(groupsList_[i].members.size()) + ")");
                    const float textH = font.lineHeight(cardScale);
                    drawTextClipped(uiShader, font, screenW, screenH, label,
                                    leftItemRects_[i].x + (12.0f * pScale),
                                    leftItemRects_[i].y + (cardH - textH) * 0.5f,
                                    cardScale, glm::vec4(1.0f),
                                    leftItemRects_[i].w - (24.0f * pScale));
                }
            }
        }

        if (portraitLayout) {
            drawDitherBox(uiShader, screenW, screenH, accountBadgeRect_,
                          glm::vec4(0.12f, 0.26f, 0.52f, 1.0f),
                          glm::vec4(0.22f, 0.44f, 0.74f, 1.0f),
                          glm::vec4(0.48f, 0.92f, 0.96f, 1.0f), borderPx);
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, acctLabel,
                                    accountBadgeRect_.x, accountBadgeRect_.y,
                                    accountBadgeRect_.w, accountBadgeRect_.h,
                                    glm::vec4(0.92f, 0.99f, 1.0f, 1.0f),
                                    1.0f, 5.5f);

            drawDitherBox(uiShader, screenW, screenH, logoutBtnRect_,
                          glm::vec4(0.36f, 0.14f, 0.46f, 1.0f),
                          glm::vec4(0.54f, 0.18f, 0.52f, 1.0f),
                          glm::vec4(0.95f, 0.64f, 0.88f, 1.0f), borderPx);
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, logoutLabel,
                                    logoutBtnRect_.x, logoutBtnRect_.y,
                                    logoutBtnRect_.w, logoutBtnRect_.h,
                                    glm::vec4(1.0f, 0.92f, 0.96f, 1.0f),
                                    1.0f, 5.5f);
        }
    }

    const DirectThread* th = currentThread();
    if (th == nullptr) {
        return;
    }
    if (portraitLayout && !mobileChatActive_) {
        return;
    }

    const float rightX = portraitLayout ? padX : (leftPane.x + leftPane.w + 14.0f);
    const float rightW = portraitLayout
        ? std::max(160.0f, fw - padX * 2.0f)
        : std::max(160.0f, (fw - 14.0f) - (leftPane.x + leftPane.w + 14.0f));
    RectF rightPane{rightX, bodyTop, rightW, bodyH};

    drawDitherBox(uiShader, screenW, screenH, rightPane,
                  glm::vec4(0.08f, 0.12f, 0.28f, 1.0f),
                  glm::vec4(0.15f, 0.14f, 0.38f, 1.0f),
                  glm::vec4(0.66f, 0.54f, 0.98f, 1.0f), borderPx);

    const float chatPad = portraitLayout ? (10.0f * pScale) : 12.0f;
    const float chatHdrH = portraitLayout ? (46.0f * pScale) : 38.0f;

    portraitBackRect_ = {0.0f, 0.0f, 0.0f, 0.0f};
    float backW = 0.0f;
    if (portraitLayout && mobileChatActive_) {
        backW = chatHdrH;
        portraitBackRect_ = {rightPane.x + chatPad, rightPane.y + chatPad, backW, chatHdrH};
        drawDitherBox(uiShader, screenW, screenH, portraitBackRect_,
                      glm::vec4(0.16f, 0.32f, 0.62f, 1.0f),
                      glm::vec4(0.28f, 0.20f, 0.64f, 1.0f),
                      glm::vec4(0.62f, 0.98f, 0.94f, 1.0f), borderPx);
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, "<-",
                                portraitBackRect_.x, portraitBackRect_.y,
                                portraitBackRect_.w, portraitBackRect_.h,
                                glm::vec4(1.0f), 1.0f, 5.5f);
    }

    const float addW = (topTab_ == TopTab::Groups) ? (portraitLayout ? chatHdrH : 36.0f) : 0.0f;
    const float headerX = rightPane.x + chatPad + (backW > 0.0f ? (backW + (8.0f * pScale)) : 0.0f);
    chatHeaderRect_ = {
        headerX,
        rightPane.y + chatPad,
        std::max(80.0f, (rightPane.x + rightPane.w - chatPad) - headerX - (addW > 0.0f ? (addW + (8.0f * (portraitLayout ? pScale : 1.0f))) : 0.0f)),
        chatHdrH
    };
    drawDitherBox(uiShader, screenW, screenH, chatHeaderRect_,
                  glm::vec4(0.12f, 0.26f, 0.50f, 1.0f),
                  glm::vec4(0.24f, 0.18f, 0.54f, 1.0f),
                  glm::vec4(0.54f, 0.95f, 0.90f, 1.0f), borderPx);

    const float hdrScale = portraitLayout ? (1.8f * pScale * 0.65f) : 1.8f;
    std::string hTitle = th->peerName + "  [" + std::to_string(th->members.size()) + "]";
    drawTextClipped(uiShader, font, screenW, screenH, hTitle,
                    chatHeaderRect_.x + (12.0f * (portraitLayout ? pScale : 1.0f)),
                    chatHeaderRect_.y + (chatHdrH - font.lineHeight(hdrScale)) * 0.5f,
                    hdrScale, glm::vec4(0.92f, 0.99f, 1.0f, 1.0f),
                    chatHeaderRect_.w - (24.0f * (portraitLayout ? pScale : 1.0f)));

    if (topTab_ == TopTab::Groups) {
        chatAddMemberRect_ = {
            chatHeaderRect_.x + chatHeaderRect_.w + (8.0f * (portraitLayout ? pScale : 1.0f)),
            rightPane.y + chatPad,
            addW,
            chatHdrH
        };
        drawDitherBox(uiShader, screenW, screenH, chatAddMemberRect_,
                      glm::vec4(0.14f, 0.56f, 0.64f, 1.0f),
                      glm::vec4(0.22f, 0.74f, 0.76f, 1.0f),
                      glm::vec4(0.68f, 1.00f, 0.94f, 1.0f), borderPx);
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, "+",
                                chatAddMemberRect_.x, chatAddMemberRect_.y,
                                chatAddMemberRect_.w, chatAddMemberRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 6.0f : 4.0f);
    }

    if (membersModalOpen_) {
        const float memH = portraitLayout ? (46.0f * pScale) : 96.0f;
        RectF memBox{rightPane.x + chatPad * 1.5f, rightPane.y + chatPad + chatHdrH + (6.0f * pScale), rightPane.w - chatPad * 3.0f, memH};
        drawDitherBox(uiShader, screenW, screenH, memBox,
                      glm::vec4(0.14f, 0.18f, 0.42f, 1.0f),
                      glm::vec4(0.28f, 0.16f, 0.56f, 1.0f),
                      glm::vec4(0.88f, 0.68f, 1.00f, 1.0f), borderPx);
        std::string joinedMembers;
        for (size_t i = 0; i < th->members.size(); ++i) {
            if (i > 0) joinedMembers += ", ";
            joinedMembers += th->members[i];
        }
        drawTextClipped(uiShader, font, screenW, screenH, joinedMembers,
                        memBox.x + 12.0f, memBox.y + 14.0f, hdrScale * 0.9f,
                        glm::vec4(0.95f, 0.92f, 1.00f, 1.0f), memBox.w - 24.0f);
    }

    const float barH = portraitLayout ? (48.0f * pScale) : 40.0f;
    const float barBottomMargin = portraitLayout ? (22.0f * pScale) : 12.0f;
    const float barY = rightPane.y + rightPane.h - barH - barBottomMargin;
    const float plusW = portraitLayout ? (48.0f * pScale) : 40.0f;
    const float sendW = portraitLayout ? (86.0f * pScale) : 72.0f;
    const float barGap = portraitLayout ? (8.0f * pScale) : 8.0f;
    chatPlusRect_  = {rightPane.x + chatPad, barY, plusW, barH};
    chatSendRect_  = {rightPane.x + rightPane.w - chatPad - sendW, barY, sendW, barH};
    chatInputRect_ = {
        chatPlusRect_.x + plusW + barGap,
        barY,
        std::max(80.0f, chatSendRect_.x - (chatPlusRect_.x + plusW + barGap) - barGap),
        barH
    };

    const float msgTop = rightPane.y + chatPad + chatHdrH + (12.0f * (portraitLayout ? pScale : 1.0f));
    const float msgAreaH = std::max(60.0f, barY - (12.0f * (portraitLayout ? pScale : 1.0f)) - msgTop);
    const float bubbleScale = portraitLayout ? (1.7f * pScale * 0.65f) : 1.7f;
    const float bubbleH = portraitLayout ? (42.0f * pScale) : 32.0f;
    const float bubbleGap = portraitLayout ? (10.0f * pScale) : 8.0f;

    int firstMsg = std::max(0, static_cast<int>(th->messages.size()) - 4);
    float curY = msgTop;
    for (size_t i = static_cast<size_t>(firstMsg); i < th->messages.size(); ++i) {
        const auto& m = th->messages[i];
        std::string content = (m.tag.empty() ? "" : (m.tag + " ")) + m.text;
        if (m.isPoll) {
            content += " [A:" + std::to_string(m.votesA) + " B:" + std::to_string(m.votesB) + "]";
        }
        float bw = std::clamp(font.measureTextWidth(content, bubbleScale) + (28.0f * pScale), 140.0f, rightPane.w * 0.78f);
        if (curY + bubbleH > msgTop + msgAreaH) break;

        float bx = m.fromSelf ? (rightPane.x + rightPane.w - chatPad - bw) : (rightPane.x + chatPad);
        RectF bubble{bx, curY, bw, bubbleH};

        if (m.fromSelf) {
            drawDitherBox(uiShader, screenW, screenH, bubble,
                          glm::vec4(0.14f, 0.62f, 0.88f, 1.0f),
                          glm::vec4(0.34f, 0.84f, 0.98f, 1.0f),
                          glm::vec4(0.76f, 0.98f, 1.00f, 1.0f), borderPx);
            drawTextClipped(uiShader, font, screenW, screenH, content,
                            bubble.x + (10.0f * pScale),
                            bubble.y + (bubbleH - font.lineHeight(bubbleScale)) * 0.5f,
                            bubbleScale, glm::vec4(0.05f, 0.12f, 0.24f, 1.0f),
                            bubble.w - (20.0f * pScale));
        } else {
            drawDitherBox(uiShader, screenW, screenH, bubble,
                          glm::vec4(0.08f, 0.56f, 0.42f, 1.0f),
                          glm::vec4(0.18f, 0.78f, 0.56f, 1.0f),
                          glm::vec4(0.62f, 1.00f, 0.82f, 1.0f), borderPx);
            drawTextClipped(uiShader, font, screenW, screenH, content,
                            bubble.x + (10.0f * pScale),
                            bubble.y + (bubbleH - font.lineHeight(bubbleScale)) * 0.5f,
                            bubbleScale, glm::vec4(0.04f, 0.16f, 0.12f, 1.0f),
                            bubble.w - (20.0f * pScale));
        }
        curY += bubbleH + bubbleGap;
    }

    if (pollModalOpen_) {
        const float pollH = portraitLayout ? (46.0f * pScale) : 38.0f;
        pollBoxRect_    = {chatPlusRect_.x, barY - pollH - (8.0f * pScale), chatInputRect_.w, pollH};
        pollSubmitRect_ = {chatSendRect_.x, barY - pollH - (8.0f * pScale), chatSendRect_.w, pollH};
        drawDitherBox(uiShader, screenW, screenH, pollBoxRect_,
                      glm::vec4(0.12f, 0.24f, 0.48f, 1.0f), glm::vec4(0.22f, 0.36f, 0.64f, 1.0f),
                      glm::vec4(0.56f, 0.98f, 0.92f, 1.0f), borderPx);
        drawTextClipped(uiShader, font, screenW, screenH,
                        draftPollQ_ + (activeInput_ == InputField::PollQuestion ? "_" : ""),
                        pollBoxRect_.x + 8.0f, pollBoxRect_.y + (pollH - font.lineHeight(bubbleScale)) * 0.5f,
                        bubbleScale, glm::vec4(1.0f), pollBoxRect_.w - 16.0f);
        drawDitherBox(uiShader, screenW, screenH, pollSubmitRect_,
                      glm::vec4(0.12f, 0.58f, 0.64f, 1.0f), glm::vec4(0.22f, 0.76f, 0.76f, 1.0f),
                      glm::vec4(0.68f, 1.00f, 0.94f, 1.0f), borderPx);
        drawCenteredButtonLabel(font, uiShader, screenW, screenH, "POLL",
                                pollSubmitRect_.x, pollSubmitRect_.y,
                                pollSubmitRect_.w, pollSubmitRect_.h,
                                glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);
    }

    if (plusMenuOpen_) {
        const char* optsEn[4] = {"FILE", "IMAGE", "CAMERA", "CREATE POLL"};
        const char* optsAr[4] = {"اختيار ملف", "اختيار صورة", "التصوير بالكاميرا", "انشاء تصويت"};
        const float menuW = portraitLayout ? std::min(rightPane.w - chatPad * 2.0f, 240.0f * pScale) : 190.0f;
        const float itemH = portraitLayout ? (44.0f * pScale) : 30.0f;
        const float menuH = itemH * 4.0f + (12.0f * (portraitLayout ? pScale : 1.0f));
        RectF menuBg{chatPlusRect_.x, barY - menuH - (8.0f * pScale), menuW, menuH};
        drawDitherBox(uiShader, screenW, screenH, menuBg,
                      glm::vec4(0.10f, 0.16f, 0.38f, 1.0f),
                      glm::vec4(0.24f, 0.14f, 0.52f, 1.0f),
                      glm::vec4(0.64f, 0.96f, 0.92f, 1.0f), borderPx);
        for (int op = 0; op < 4; ++op) {
            plusOptionRects_[op] = {
                menuBg.x + (6.0f * (portraitLayout ? pScale : 1.0f)),
                menuBg.y + (6.0f * (portraitLayout ? pScale : 1.0f)) + static_cast<float>(op) * itemH,
                menuW - (12.0f * (portraitLayout ? pScale : 1.0f)),
                itemH - (4.0f * (portraitLayout ? pScale : 1.0f))
            };
            drawDitherBox(uiShader, screenW, screenH, plusOptionRects_[op],
                          glm::vec4(0.14f, 0.26f, 0.52f, 1.0f), glm::vec4(0.32f, 0.18f, 0.62f, 1.0f),
                          glm::vec4(0.76f, 0.84f, 1.00f, 1.0f), borderPx);
            drawCenteredButtonLabel(font, uiShader, screenW, screenH, isAr ? optsAr[op] : optsEn[op],
                                    plusOptionRects_[op].x, plusOptionRects_[op].y,
                                    plusOptionRects_[op].w, plusOptionRects_[op].h,
                                    glm::vec4(1.0f), 1.0f, portraitLayout ? 5.0f : 4.0f);
        }
    }

    drawDitherBox(uiShader, screenW, screenH, chatPlusRect_,
                  glm::vec4(0.38f, 0.18f, 0.72f, 1.0f), glm::vec4(0.18f, 0.52f, 0.78f, 1.0f),
                  glm::vec4(0.78f, 0.96f, 1.00f, 1.0f), borderPx);
    drawCenteredButtonLabel(font, uiShader, screenW, screenH, "+",
                            chatPlusRect_.x, chatPlusRect_.y, chatPlusRect_.w, chatPlusRect_.h,
                            glm::vec4(1.0f), 1.0f, portraitLayout ? 6.0f : 4.0f);

    drawDitherBox(uiShader, screenW, screenH, chatInputRect_,
                  glm::vec4(0.09f, 0.20f, 0.40f, 1.0f), glm::vec4(0.16f, 0.32f, 0.56f, 1.0f),
                  activeInput_ == InputField::ChatMessage ? glm::vec4(0.56f, 0.98f, 0.92f, 1.0f) : glm::vec4(0.48f, 0.68f, 0.94f, 1.0f), borderPx);
    drawTextClipped(uiShader, font, screenW, screenH,
                    draftMessage_ + (activeInput_ == InputField::ChatMessage ? "_" : ""),
                    chatInputRect_.x + (10.0f * (portraitLayout ? pScale : 1.0f)),
                    chatInputRect_.y + (barH - font.lineHeight(bubbleScale)) * 0.5f,
                    bubbleScale, glm::vec4(1.0f),
                    chatInputRect_.w - (20.0f * (portraitLayout ? pScale : 1.0f)));

    drawDitherBox(uiShader, screenW, screenH, chatSendRect_,
                  glm::vec4(0.10f, 0.56f, 0.64f, 1.0f), glm::vec4(0.20f, 0.76f, 0.76f, 1.0f),
                  glm::vec4(0.68f, 1.00f, 0.94f, 1.0f), borderPx);
    const std::string snd = isAr ? "ارسل" : "SEND";
    drawCenteredButtonLabel(font, uiShader, screenW, screenH, snd,
                            chatSendRect_.x, chatSendRect_.y,
                            chatSendRect_.w, chatSendRect_.h,
                            glm::vec4(1.0f), 1.0f, portraitLayout ? 5.5f : 4.0f);
}