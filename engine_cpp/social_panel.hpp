// social_panel.hpp
#pragma once

#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

#include "network_social.hpp"
#include "pixel_font.hpp"
#include "shader.hpp"
#include <cstdint>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include <vector>

struct DirectThread {
    std::string peerName;
    bool isPublic = false;
    engine::net::PeerEndpoint peerEndpoint;
    std::vector<std::string> members;
    struct Msg {
        bool fromSelf = false;
        std::string sender;
        std::string text;
        std::string tag;
        bool isPoll = false;
        std::string pollQ;
        int votesA = 0;
        int votesB = 0;
    };
    std::vector<Msg> messages;
};

class SocialPanel {
public:
    enum class TopTab {
        Friends = 0,
        Groups = 1
    };

    enum class AuthMode {
        Login = 0,
        CreateAccount = 1
    };

    enum class WizardStep {
        None = 0,
        Step1Friends,
        Step2Name,
        Step3Privacy,
        Step4Loading
    };

    enum class InputField {
        None = 0,
        AuthUsername,
        AuthPassword,
        UnifiedSearch,
        NewGroupName,
        ChatMessage,
        PollQuestion
    };

    SocialPanel() = default;
    ~SocialPanel();

    SocialPanel(const SocialPanel&) = delete;
    SocialPanel& operator=(const SocialPanel&) = delete;

    bool init();
    void update(float dt);

    bool isOpen() const { return open_; }
    void setOpen(bool o);
    void toggleOpen();

    bool isLoggedIn() const { return loggedIn_; }
    const std::string& accountName() const { return accountName_; }

    void handleTextInput(const char* utf8Text);
    void handleBackspace();
    void handleClick(float px, float py, int screenW, int screenH, UiLanguage lang);

    void render(ShaderProgram& uiShader, PixelFont& font, int screenW, int screenH, UiLanguage lang) const;
    void renderTopRightBadge(ShaderProgram& uiShader, PixelFont& font, int screenW, int screenH) const;

private:
    struct RectF {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    struct SearchHit {
        std::string label;
        bool isGroup = false;
        bool isPublic = false;
        engine::net::PeerEndpoint endpoint;
    };

    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;
    mutable GLuint ditherTex_ = 0;
    mutable glm::vec4 cachedDitherA_{-1.0f};
    mutable glm::vec4 cachedDitherB_{-1.0f};

    bool open_ = false;
    bool loggedIn_ = false;
    std::string accountName_;

    engine::net::NetworkSocialManager netManager_;
    std::unordered_map<std::string, engine::net::PeerEndpoint> knownUserEndpoints_;
    std::vector<engine::net::UserProfile> remoteUserHits_;
    std::vector<engine::net::PublicGroup> remoteGroupHits_;

    std::string activeCloudThreadId_;
    float cloudPollAccumSec_ = 0.0f;
    std::unordered_map<std::string, std::vector<std::string>> seenCloudMessageIds_;

    AuthMode authMode_ = AuthMode::Login;
    std::string authUserInput_;
    std::string authPassInput_;
    std::string authStatusMsg_;
    std::unordered_map<std::string, std::string> registeredAccounts_;

    TopTab topTab_ = TopTab::Friends;
    bool searchOpen_ = false;
    float searchFlashTimer_ = 0.0f;
    std::string searchQuery_;

    WizardStep wizardStep_ = WizardStep::None;
    InputField activeInput_ = InputField::None;

    std::vector<std::string> knownUsers_ = {
        "STARLIGHT", "NOVA_BLOCK", "MOON_CRAFT", "SOLAR_FOX", "PIXEL_MAGE"
    };
    std::vector<std::string> publicDirectoryGroups_ = {
        "ASTRAL BUILDERS", "SKY PORTAL LAB", "COSMIC CODERS"
    };

    std::vector<DirectThread> friendsList_;
    std::vector<DirectThread> groupsList_;

    int selectedFriendIdx_ = -1;
    int selectedGroupIdx_ = -1;

    std::vector<bool> wizardFriendChecks_;
    std::string draftGroupName_ = "COSMIC GUILD";
    bool draftGroupPublic_ = true;
    float wizardTimer_ = 0.0f;
    static constexpr float WIZARD_LOADING_SEC = 1.2f;

    std::string draftMessage_;
    bool plusMenuOpen_ = false;
    bool pollModalOpen_ = false;
    std::string draftPollQ_ = "START WORLD RAID?";
    bool membersModalOpen_ = false;
    int mediaSeq_ = 1;

    bool logoutConfirmOpen_ = false;
    mutable RectF logoutConfirmBoxRect_{};
    mutable RectF logoutYesRect_{};
    mutable RectF logoutNoRect_{};

    bool mobileChatActive_ = false;
    mutable RectF portraitBackRect_{};
    mutable RectF authTabLoginRect_{};
    mutable RectF authTabCreateRect_{};
    mutable RectF authUserRect_{};
    mutable RectF authPassRect_{};
    mutable RectF authSubmitRect_{};

    mutable RectF tabFriendsRect_{};
    mutable RectF tabGroupsRect_{};
    mutable RectF searchIconRect_{};
    mutable RectF searchBarRect_{};
    mutable RectF accountBadgeRect_{};
    mutable RectF logoutBtnRect_{};
    mutable RectF closePageRect_{};

    mutable RectF leftCreateGroupRect_{};
    mutable RectF leftItemRects_[6]{};
    mutable RectF searchResultRects_[6]{};

    mutable RectF wizardRowRects_[6]{};
    mutable RectF wizardBackRect_{};
    mutable RectF wizardNextRect_{};
    mutable RectF wizardNameRect_{};
    mutable RectF wizardPubRect_{};
    mutable RectF wizardPrivRect_{};

    mutable RectF chatHeaderRect_{};
    mutable RectF chatAddMemberRect_{};
    mutable RectF chatInputRect_{};
    mutable RectF chatSendRect_{};
    mutable RectF chatPlusRect_{};
    mutable RectF plusOptionRects_[4]{};
    mutable RectF pollBoxRect_{};
    mutable RectF pollSubmitRect_{};

    static bool contains(const RectF& r, float px, float py);
    static std::string resolveSavePath();
    static std::string makeThreadId(const std::string& selfUser, const DirectThread& th, bool isGroup);
    void syncActiveCloudThread(float dt, bool forcePoll = false);

    void loadAccountState();
    void saveAccountState() const;
    void logoutAccount();
    void registerKnownUserIfMissing(const std::string& user);
    void triggerRemoteSearch();

    void beginInput(InputField field);
    void endInput();
    void appendInput(const char* utf8Text);
    void popInput();
    void submitAuth(UiLanguage lang);

    DirectThread* currentThread();
    const DirectThread* currentThread() const;
    std::vector<SearchHit> computeSearchHits() const;
    void addOrOpenSearchHit(const SearchHit& hit);
    void finishWizardGroup();
    void addMemberToActiveGroup();
    void sendTextMessage();
    void addPlusAttachment(int optionIdx);

    void drawMagnifierIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btnRect,
        const glm::vec4& glassCol,
        const glm::vec4& handleCol
    ) const;

    void drawDitherQuad(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float x,
        float y,
        float w,
        float h,
        const glm::vec4& colA,
        const glm::vec4& colB
    ) const;

    void drawDitherBox(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& fillA,
        const glm::vec4& fillB,
        const glm::vec4& borderCol,
        float borderPx = 2.0f
    ) const;

    void drawTextClipped(
        ShaderProgram& uiShader,
        PixelFont& font,
        int screenW,
        int screenH,
        const std::string& text,
        float x,
        float y,
        float scale,
        const glm::vec4& color,
        float maxWidth = -1.0f
    ) const;
};