// network_social.cpp
#include "network_social.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <sstream>

#if defined(_WIN32)
    #include <winhttp.h>
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "winhttp.lib")
#elif defined(__ANDROID__)
    #include <SDL.h>
    #include <jni.h>
    #include <errno.h>
#else
    #include <curl/curl.h>
    #include <errno.h>
#endif

namespace engine::net {

namespace {

#if !defined(_WIN32)
int getLastSocketError() {
    return errno;
}

bool isWouldBlockError(int err) {
    return err == EWOULDBLOCK || err == EAGAIN;
}
#else
int getLastSocketError() {
    return WSAGetLastError();
}

bool isWouldBlockError(int err) {
    return err == WSAEWOULDBLOCK;
}
#endif

#if !defined(_WIN32) && !defined(__ANDROID__)
size_t curlWriteCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    out->append(ptr, size * nmemb);
    return size * nmemb;
}
#endif

bool extractJsonString(const std::string& obj, const std::string& key, std::string& outVal) {
    const std::string pattern = "\"" + key + "\"";
    auto pos = obj.find(pattern);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    pos = obj.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    ++pos;

    std::string result;
    while (pos < obj.size()) {
        char c = obj[pos++];
        if (c == '\\' && pos < obj.size()) {
            char esc = obj[pos++];
            switch (esc) {
                case '"':  result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case 'n':  result.push_back('\n'); break;
                case 'r':  result.push_back('\r'); break;
                case 't':  result.push_back('\t'); break;
                default:   result.push_back(esc); break;
            }
        } else if (c == '"') {
            outVal = std::move(result);
            return true;
        } else {
            result.push_back(c);
        }
    }
    return false;
}

bool extractJsonUint16(const std::string& obj, const std::string& key, uint16_t& outVal) {
    const std::string pattern = "\"" + key + "\"";
    auto pos = obj.find(pattern);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < obj.size() && std::isspace(static_cast<unsigned char>(obj[pos]))) ++pos;

    std::string numStr;
    while (pos < obj.size() && std::isdigit(static_cast<unsigned char>(obj[pos]))) {
        numStr.push_back(obj[pos++]);
    }
    if (numStr.empty()) return false;
    outVal = static_cast<uint16_t>(std::stoul(numStr));
    return true;
}

bool extractJsonSizeT(const std::string& obj, const std::string& key, std::size_t& outVal) {
    const std::string pattern = "\"" + key + "\"";
    auto pos = obj.find(pattern);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < obj.size() && std::isspace(static_cast<unsigned char>(obj[pos]))) ++pos;

    std::string numStr;
    while (pos < obj.size() && std::isdigit(static_cast<unsigned char>(obj[pos]))) {
        numStr.push_back(obj[pos++]);
    }
    if (numStr.empty()) return false;
    outVal = static_cast<std::size_t>(std::stoull(numStr));
    return true;
}

bool extractJsonInt64(const std::string& obj, const std::string& key, int64_t& outVal) {
    const std::string pattern = "\"" + key + "\"";
    auto pos = obj.find(pattern);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < obj.size() && std::isspace(static_cast<unsigned char>(obj[pos]))) ++pos;

    std::string numStr;
    if (pos < obj.size() && obj[pos] == '-') {
        numStr.push_back(obj[pos++]);
    }
    while (pos < obj.size() && std::isdigit(static_cast<unsigned char>(obj[pos]))) {
        numStr.push_back(obj[pos++]);
    }
    if (numStr.empty() || numStr == "-") return false;
    outVal = static_cast<int64_t>(std::stoll(numStr));
    return true;
}

bool extractJsonBool(const std::string& obj, const std::string& key, bool& outVal) {
    const std::string pattern = "\"" + key + "\"";
    auto pos = obj.find(pattern);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < obj.size() && std::isspace(static_cast<unsigned char>(obj[pos]))) ++pos;

    if (obj.compare(pos, 4, "true") == 0) {
        outVal = true;
        return true;
    }
    if (obj.compare(pos, 5, "false") == 0) {
        outVal = false;
        return true;
    }
    return false;
}

// يفكك سواء مصفوفة JSON [...] أو قاموس Firebase JSON {"key1":{...}, "key2":{...}}
std::vector<std::pair<std::string, std::string>> splitJsonEntries(const std::string& json) {
    std::vector<std::pair<std::string, std::string>> entries;
    std::size_t firstNonSpace = 0;
    while (firstNonSpace < json.size() && std::isspace(static_cast<unsigned char>(json[firstNonSpace]))) {
        ++firstNonSpace;
    }
    if (firstNonSpace >= json.size() || json == "null") return entries;

    const bool isRootMap = (json[firstNonSpace] == '{');
    int depth = 0;
    bool inString = false;
    std::size_t objStart = std::string::npos;
    std::string lastKey;
    std::string currentStr;
    std::size_t strStart = std::string::npos;

    for (std::size_t i = firstNonSpace; i < json.size(); ++i) {
        char c = json[i];
        if (c == '"' && (i == 0 || json[i - 1] != '\\')) {
            if (!inString) {
                inString = true;
                strStart = i + 1;
            } else {
                inString = false;
                if (isRootMap && depth == 1 && strStart != std::string::npos) {
                    currentStr = json.substr(strStart, i - strStart);
                }
            }
            continue;
        }
        if (inString) continue;

        if (isRootMap && depth == 1 && c == ':') {
            lastKey = currentStr;
        }

        if (c == '{') {
            if (isRootMap) {
                if (depth == 1) objStart = i;
            } else {
                if (depth == 0) objStart = i;
            }
            ++depth;
        } else if (c == '}') {
            --depth;
            if (isRootMap) {
                if (depth == 1 && objStart != std::string::npos) {
                    entries.emplace_back(lastKey, json.substr(objStart, i - objStart + 1));
                    objStart = std::string::npos;
                    lastKey.clear();
                }
            } else {
                if (depth == 0 && objStart != std::string::npos) {
                    entries.emplace_back("", json.substr(objStart, i - objStart + 1));
                    objStart = std::string::npos;
                }
            }
        }
    }
    return entries;
}

} // namespace

std::string fnv1a64Hex(const std::string& input) {
    const uint64_t h = fnv1a64(input);
    std::ostringstream oss;
    oss << std::hex << std::nouppercase << std::setfill('0') << std::setw(16) << h;
    return oss.str();
}

std::string NetworkSocialManager::toUpperCopy(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    return out;
}

NetworkSocialManager::NetworkSocialManager() = default;

NetworkSocialManager::~NetworkSocialManager() {
    stop();
}

bool NetworkSocialManager::start(const NetworkSocialConfig& config) {
    if (running_.load()) return true;

    config_ = config;
    while (!config_.registryBaseUrl.empty() && config_.registryBaseUrl.back() == '/') {
        config_.registryBaseUrl.pop_back();
    }

    if (!initSocketLayer()) {
        pushEvent(SocialEvent{SocialEventType::NetworkError, "", "", 0,
                            "Failed to initialize socket layer", false, {}, {}, "", {}});
        return false;
    }

    if (!openNonBlockingUdpSocket(config_.bindIp, config_.localUdpPort)) {
        shutdownSocketLayer();
        pushEvent(SocialEvent{SocialEventType::NetworkError, "", "", 0,
                            "Failed to open non-blocking UDP socket", false, {}, {}, "", {}});
        return false;
    }

    running_.store(true);
    udpThread_ = std::thread(&NetworkSocialManager::udpReceiveLoop, this);
    return true;
}

void NetworkSocialManager::stop() {
    if (!running_.exchange(false)) {
        closeUdpSocket();
        shutdownSocketLayer();
        return;
    }

    closeUdpSocket();

    if (udpThread_.joinable()) {
        udpThread_.join();
    }

    {
        std::lock_guard<std::mutex> lock(bgThreadsMutex_);
        for (auto& t : workerThreads_) {
            if (t.joinable()) {
                t.join();
            }
        }
        workerThreads_.clear();
    }

    shutdownSocketLayer();
}

bool NetworkSocialManager::initSocketLayer() {
    if (socketLayerReady_.load()) return true;

#if defined(_WIN32)
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return false;
    }
#elif !defined(__ANDROID__)
    static bool curlGlobalInitialized = false;
    if (!curlGlobalInitialized) {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
            return false;
        }
        curlGlobalInitialized = true;
    }
#endif

    socketLayerReady_.store(true);
    return true;
}

void NetworkSocialManager::shutdownSocketLayer() {
    if (!socketLayerReady_.exchange(false)) return;

#if defined(_WIN32)
    WSACleanup();
#endif
}

bool NetworkSocialManager::openNonBlockingUdpSocket(const std::string& bindIp, uint16_t port) {
    closeUdpSocket();

    SocketHandle sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == kInvalidSocket) {
        return false;
    }

    int reuseAddr = 1;
#if defined(_WIN32)
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuseAddr), sizeof(reuseAddr));

    u_long nonBlocking = 1;
    if (ioctlsocket(sock, FIONBIO, &nonBlocking) != 0) {
        closesocket(sock);
        return false;
    }
#else
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuseAddr, sizeof(reuseAddr));

    int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0 || fcntl(sock, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(sock);
        return false;
    }
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (bindIp.empty() || bindIp == "0.0.0.0") {
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
    } else {
        in_addr parsed{};
        if (inet_pton(AF_INET, bindIp.c_str(), &parsed) != 1) {
#if defined(_WIN32)
            closesocket(sock);
#else
            close(sock);
#endif
            return false;
        }
        addr.sin_addr = parsed;
    }

    if (::bind(sock, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
#if defined(_WIN32)
        closesocket(sock);
#else
        close(sock);
#endif
        return false;
    }

    udpSocket_ = sock;
    return true;
}

void NetworkSocialManager::closeUdpSocket() {
    if (udpSocket_ == kInvalidSocket) return;

#if defined(_WIN32)
    closesocket(udpSocket_);
#else
    close(udpSocket_);
#endif
    udpSocket_ = kInvalidSocket;
}

void NetworkSocialManager::udpReceiveLoop() {
    constexpr std::size_t kMaxPacketSize = 4096;
    char buffer[kMaxPacketSize];

    while (running_.load()) {
        if (udpSocket_ == kInvalidSocket) break;

        sockaddr_in senderAddr{};
#if defined(_WIN32)
        int addrLen = sizeof(senderAddr);
        int received = recvfrom(udpSocket_, buffer, static_cast<int>(kMaxPacketSize - 1), 0,
                                reinterpret_cast<sockaddr*>(&senderAddr), &addrLen);
#else
        socklen_t addrLen = sizeof(senderAddr);
        ssize_t received = recvfrom(udpSocket_, buffer, kMaxPacketSize - 1, 0,
                                    reinterpret_cast<sockaddr*>(&senderAddr), &addrLen);
#endif

        if (received > 0) {
            buffer[received] = '\0';
            std::string rawPacket(buffer, static_cast<std::size_t>(received));

            char ipBuf[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &senderAddr.sin_addr, ipBuf, sizeof(ipBuf));
            const uint16_t senderPort = ntohs(senderAddr.sin_port);

            SocialEvent ev;
            ev.type = SocialEventType::P2PChatMessage;
            ev.senderIp = ipBuf;
            ev.senderPort = senderPort;
            ev.success = true;

            const std::string prefix = "P2P_CHAT|";
            if (rawPacket.rfind(prefix, 0) == 0) {
                auto firstSep = rawPacket.find('|', prefix.size());
                if (firstSep != std::string::npos) {
                    ev.senderUsername = rawPacket.substr(prefix.size(), firstSep - prefix.size());
                    ev.payload = rawPacket.substr(firstSep + 1);
                } else {
                    ev.senderUsername = "PEER";
                    ev.payload = rawPacket;
                }
            } else {
                ev.senderUsername = "PEER";
                ev.payload = std::move(rawPacket);
            }

            pushEvent(std::move(ev));
        } else if (received == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } else {
            const int err = getLastSocketError();
            if (isWouldBlockError(err)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            } else if (running_.load()) {
                pushEvent(SocialEvent{SocialEventType::NetworkError, "", "", 0,
                                    "UDP recvfrom error code: " + std::to_string(err),
                                    false, {}, {}, "", {}});
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
        }
    }
}

bool NetworkSocialManager::sendP2PMessage(const PeerEndpoint& target,
                                          const std::string& senderUsername,
                                          const std::string& message) {
    if (!running_.load() || udpSocket_ == kInvalidSocket) return false;

    sockaddr_in destAddr{};
    destAddr.sin_family = AF_INET;
    destAddr.sin_port = htons(target.port);
    if (inet_pton(AF_INET, target.ip.c_str(), &destAddr.sin_addr) != 1) {
        return false;
    }

    const std::string packet = "P2P_CHAT|" + senderUsername + "|" + message;
#if defined(_WIN32)
    int sent = sendto(udpSocket_, packet.c_str(), static_cast<int>(packet.size()), 0,
                      reinterpret_cast<const sockaddr*>(&destAddr), sizeof(destAddr));
    return sent != SOCKET_ERROR;
#else
    ssize_t sent = sendto(udpSocket_, packet.c_str(), packet.size(), 0,
                          reinterpret_cast<const sockaddr*>(&destAddr), sizeof(destAddr));
    return sent >= 0;
#endif
}

void NetworkSocialManager::registerUserAsync(const std::string& username,
                                             const std::string& rawPassword,
                                             const PeerEndpoint& publicEndpoint) {
    if (!running_.load() || config_.registryBaseUrl.empty()) return;

    const std::string pwHash = fnv1a64Hex(rawPassword);

    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, username, pwHash, publicEndpoint]() {
        std::ostringstream body;
        body << "{"
             << "\"username\":\"" << jsonEscape(username) << "\","
             << "\"password_hash\":\"" << jsonEscape(pwHash) << "\","
             << "\"ip\":\"" << jsonEscape(publicEndpoint.ip) << "\","
             << "\"port\":" << publicEndpoint.port << ","
             << "\"online\":true"
             << "}";

        std::string resp;
        std::string err;
        bool ok = false;

        if (config_.useFirebaseRest) {
            const std::string path = "/users/" + sanitizePathSegment(username) + ".json";
            ok = performHttpRequest("PUT", path, body.str(), resp, err);
        } else {
            ok = performHttpRequest("POST", "/users/register", body.str(), resp, err);
        }

        SocialEvent ev;
        ev.type = SocialEventType::RegisterResult;
        ev.senderUsername = username;
        ev.senderIp = publicEndpoint.ip;
        ev.senderPort = publicEndpoint.port;
        ev.success = ok;
        ev.payload = ok ? resp : err;
        pushEvent(std::move(ev));
    });
}

void NetworkSocialManager::createPublicGroupAsync(const std::string& groupName,
                                                  const std::string& description,
                                                  std::size_t memberCount) {
    if (!running_.load() || config_.registryBaseUrl.empty()) return;

    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, groupName, description, memberCount]() {
        std::ostringstream body;
        body << "{"
             << "\"name\":\"" << jsonEscape(groupName) << "\","
             << "\"description\":\"" << jsonEscape(description) << "\","
             << "\"member_count\":" << memberCount
             << "}";

        std::string resp;
        std::string err;
        const std::string path = config_.useFirebaseRest ? "/public_groups.json" : "/groups/public";
        bool ok = performHttpRequest("POST", path, body.str(), resp, err);

        SocialEvent ev;
        ev.type = SocialEventType::CreateGroupResult;
        ev.senderUsername = groupName;
        ev.success = ok;
        ev.payload = ok ? resp : err;
        pushEvent(std::move(ev));
    });
}

void NetworkSocialManager::searchUsersAsync(const std::string& query) {
    if (!running_.load() || config_.registryBaseUrl.empty()) return;

    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, query]() {
        std::string resp;
        std::string err;
        bool ok = false;

        if (config_.useFirebaseRest) {
            ok = performHttpRequest("GET", "/users.json", "", resp, err);
        } else {
            ok = performHttpRequest("GET", "/users/search?q=" + urlEncode(query), "", resp, err);
        }

        SocialEvent ev;
        ev.type = SocialEventType::SearchUsersResult;
        ev.success = ok;
        if (ok) {
            auto allUsers = parseUsersJson(resp);
            const std::string needle = toUpperCopy(query);
            for (auto& u : allUsers) {
                if (needle.empty() || toUpperCopy(u.username).find(needle) != std::string::npos) {
                    ev.users.push_back(std::move(u));
                }
            }
            ev.payload = resp;
        } else {
            ev.payload = err;
        }
        pushEvent(std::move(ev));
    });
}

void NetworkSocialManager::searchPublicGroupsAsync(const std::string& query) {
    if (!running_.load() || config_.registryBaseUrl.empty()) return;

    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, query]() {
        std::string resp;
        std::string err;
        bool ok = false;

        if (config_.useFirebaseRest) {
            ok = performHttpRequest("GET", "/public_groups.json", "", resp, err);
        } else {
            ok = performHttpRequest("GET", "/groups/public?q=" + urlEncode(query), "", resp, err);
        }

        SocialEvent ev;
        ev.type = SocialEventType::SearchGroupsResult;
        ev.success = ok;
        if (ok) {
            auto allGroups = parseGroupsJson(resp);
            const std::string needle = toUpperCopy(query);
            for (auto& g : allGroups) {
                if (needle.empty() || toUpperCopy(g.name).find(needle) != std::string::npos) {
                    ev.groups.push_back(std::move(g));
                }
            }
            ev.payload = resp;
        } else {
            ev.payload = err;
        }
        pushEvent(std::move(ev));
    });
}

void NetworkSocialManager::sendCloudMessageAsync(const std::string& threadId,
                                               const std::string& sender,
                                               const std::string& text,
                                               const std::string& tag,
                                               int64_t timestamp) {
    if (!running_.load() || config_.registryBaseUrl.empty() || threadId.empty()) return;

    const std::string safeThreadId = sanitizePathSegment(threadId);
    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, safeThreadId, sender, text, tag, timestamp]() {
        std::ostringstream body;
        body << "{"
             << "\"sender\":\"" << jsonEscape(sender) << "\","
             << "\"text\":\"" << jsonEscape(text) << "\","
             << "\"tag\":\"" << jsonEscape(tag) << "\","
             << "\"timestamp\":" << timestamp
             << "}";

        std::string resp;
        std::string err;
        const std::string path = config_.useFirebaseRest
            ? ("/messages/" + safeThreadId + ".json")
            : ("/messages/" + safeThreadId);
        bool ok = performHttpRequest("POST", path, body.str(), resp, err);

        if (!ok) {
            pushEvent(SocialEvent{SocialEventType::NetworkError, sender, "", 0,
                                "Cloud POST failed (" + safeThreadId + "): " + err,
                                false, {}, {}, safeThreadId, {}});
        }
    });
}

void NetworkSocialManager::fetchCloudMessagesAsync(const std::string& threadId) {
    if (!running_.load() || config_.registryBaseUrl.empty() || threadId.empty()) return;

    const std::string safeThreadId = sanitizePathSegment(threadId);
    std::lock_guard<std::mutex> lock(bgThreadsMutex_);
    workerThreads_.emplace_back([this, safeThreadId]() {
        std::string resp;
        std::string err;
        const std::string path = config_.useFirebaseRest
            ? ("/messages/" + safeThreadId + ".json")
            : ("/messages/" + safeThreadId);
        bool ok = performHttpRequest("GET", path, "", resp, err);

        SocialEvent ev;
        ev.type = SocialEventType::CloudMessagesResult;
        ev.cloudThreadId = safeThreadId;
        ev.success = ok;
        if (ok) {
            ev.cloudMessages = parseCloudMessagesJson(resp);
            ev.payload = resp;
        } else {
            ev.payload = err;
        }
        pushEvent(std::move(ev));
    });
}

bool NetworkSocialManager::performHttpRequest(const std::string& method,
                                              const std::string& pathAndQuery,
                                              const std::string& body,
                                              std::string& outResponse,
                                              std::string& outError) {
    outResponse.clear();
    outError.clear();

    const std::string fullUrl = config_.registryBaseUrl + pathAndQuery;

#if defined(_WIN32)
    bool useHttps = (fullUrl.rfind("https://", 0) == 0);
    std::string withoutScheme = fullUrl.substr(useHttps ? 8 : (fullUrl.rfind("http://", 0) == 0 ? 7 : 0));

    auto slashPos = withoutScheme.find('/');
    std::string hostPort = (slashPos == std::string::npos) ? withoutScheme : withoutScheme.substr(0, slashPos);
    std::string objectPath = (slashPos == std::string::npos) ? "/" : withoutScheme.substr(slashPos);

    std::string host = hostPort;
    INTERNET_PORT port = useHttps ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    auto colonPos = hostPort.find(':');
    if (colonPos != std::string::npos) {
        host = hostPort.substr(0, colonPos);
        port = static_cast<INTERNET_PORT>(std::stoi(hostPort.substr(colonPos + 1)));
    }

    std::wstring wHost(host.begin(), host.end());
    std::wstring wPath(objectPath.begin(), objectPath.end());
    std::wstring wMethod(method.begin(), method.end());

    HINTERNET hSession = WinHttpOpen(L"GameEngineSocial/1.0",
                                     WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        outError = "WinHttpOpen failed";
        return false;
    }

    const int timeoutMs = static_cast<int>(config_.requestTimeoutSec * 1000);
    WinHttpSetTimeouts(hSession, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

    HINTERNET hConnect = WinHttpConnect(hSession, wHost.c_str(), port, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        outError = "WinHttpConnect failed";
        return false;
    }

    DWORD flags = useHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, wMethod.c_str(), wPath.c_str(),
                                            nullptr, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outError = "WinHttpOpenRequest failed";
        return false;
    }

    LPCWSTR contentTypeHeader = L"Content-Type: application/json\r\n";
    BOOL sent = WinHttpSendRequest(
        hRequest,
        body.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : contentTypeHeader,
        body.empty() ? 0 : static_cast<DWORD>(-1L),
        body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()),
        static_cast<DWORD>(body.size()),
        static_cast<DWORD>(body.size()),
        0);

    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        outError = "WinHttpSendRequest/ReceiveResponse failed";
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

    DWORD dwSize = 0;
    do {
        dwSize = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &dwSize)) break;
        if (dwSize == 0) break;

        std::string chunk(dwSize, '\0');
        DWORD dwDownloaded = 0;
        if (WinHttpReadData(hRequest, chunk.data(), dwSize, &dwDownloaded)) {
            outResponse.append(chunk.data(), dwDownloaded);
        }
    } while (dwSize > 0);

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (statusCode < 200 || statusCode >= 300) {
        outError = "HTTP status " + std::to_string(statusCode);
        return false;
    }
    return true;

#elif defined(__ANDROID__)
    // استخدام java.net.HttpURLConnection المدمجة في Android عبر SDL_AndroidGetJNIEnv()
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if (!env) {
        outError = "SDL_AndroidGetJNIEnv returned null";
        return false;
    }

    JavaVM* vm = nullptr;
    if (env->GetJavaVM(&vm) != JNI_OK || !vm) {
        outError = "GetJavaVM failed";
        return false;
    }

    bool attachedHere = false;
    JNIEnv* threadEnv = nullptr;
    jint envStat = vm->GetEnv(reinterpret_cast<void**>(&threadEnv), JNI_VERSION_1_6);
    if (envStat == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&threadEnv, nullptr) != JNI_OK) {
            outError = "AttachCurrentThread failed";
            return false;
        }
        attachedHere = true;
    } else if (envStat == JNI_OK) {
        threadEnv = env;
    } else {
        outError = "JNI GetEnv error";
        return false;
    }

    auto clearAndDetach = [&]() {
        if (threadEnv->ExceptionCheck()) {
            threadEnv->ExceptionClear();
        }
        if (attachedHere) {
            vm->DetachCurrentThread();
        }
    };

    jclass urlCls = threadEnv->FindClass("java/net/URL");
    jclass connCls = threadEnv->FindClass("java/net/HttpURLConnection");
    jclass isrCls = threadEnv->FindClass("java/io/InputStreamReader");
    jclass brCls = threadEnv->FindClass("java/io/BufferedReader");
    jclass charsetCls = threadEnv->FindClass("java/nio/charset/StandardCharsets");
    if (!urlCls || !connCls || !isrCls || !brCls || !charsetCls) {
        outError = "Failed to find Java networking classes";
        clearAndDetach();
        return false;
    }

    jmethodID urlCtor = threadEnv->GetMethodID(urlCls, "<init>", "(Ljava/lang/String;)V");
    jmethodID openConnMid = threadEnv->GetMethodID(urlCls, "openConnection", "()Ljava/net/URLConnection;");
    jmethodID setMethodMid = threadEnv->GetMethodID(connCls, "setRequestMethod", "(Ljava/lang/String;)V");
    jmethodID setConnTimeoutMid = threadEnv->GetMethodID(connCls, "setConnectTimeout", "(I)V");
    jmethodID setReadTimeoutMid = threadEnv->GetMethodID(connCls, "setReadTimeout", "(I)V");
    jmethodID setReqPropMid = threadEnv->GetMethodID(connCls, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    jmethodID setDoOutMid = threadEnv->GetMethodID(connCls, "setDoOutput", "(Z)V");
    jmethodID getOutStreamMid = threadEnv->GetMethodID(connCls, "getOutputStream", "()Ljava/io/OutputStream;");
    jmethodID getRespCodeMid = threadEnv->GetMethodID(connCls, "getResponseCode", "()I");
    jmethodID getInStreamMid = threadEnv->GetMethodID(connCls, "getInputStream", "()Ljava/io/InputStream;");
    jmethodID getErrStreamMid = threadEnv->GetMethodID(connCls, "getErrorStream", "()Ljava/io/InputStream;");
    jmethodID disconnectMid = threadEnv->GetMethodID(connCls, "disconnect", "()V");

    jstring jUrlStr = threadEnv->NewStringUTF(fullUrl.c_str());
    jobject urlObj = threadEnv->NewObject(urlCls, urlCtor, jUrlStr);
    threadEnv->DeleteLocalRef(jUrlStr);
    if (!urlObj || threadEnv->ExceptionCheck()) {
        outError = "Invalid URL in JNI";
        clearAndDetach();
        return false;
    }

    jobject connObj = threadEnv->CallObjectMethod(urlObj, openConnMid);
    threadEnv->DeleteLocalRef(urlObj);
    if (!connObj || threadEnv->ExceptionCheck()) {
        outError = "openConnection failed";
        clearAndDetach();
        return false;
    }

    jstring jMethod = threadEnv->NewStringUTF(method.c_str());
    threadEnv->CallVoidMethod(connObj, setMethodMid, jMethod);
    threadEnv->DeleteLocalRef(jMethod);

    const jint timeoutMs = static_cast<jint>(config_.requestTimeoutSec * 1000);
    threadEnv->CallVoidMethod(connObj, setConnTimeoutMid, timeoutMs);
    threadEnv->CallVoidMethod(connObj, setReadTimeoutMid, timeoutMs);

    jstring jKeyCT = threadEnv->NewStringUTF("Content-Type");
    jstring jValCT = threadEnv->NewStringUTF("application/json; charset=UTF-8");
    threadEnv->CallVoidMethod(connObj, setReqPropMid, jKeyCT, jValCT);
    threadEnv->DeleteLocalRef(jKeyCT);
    threadEnv->DeleteLocalRef(jValCT);

    if (!body.empty() && method != "GET") {
        threadEnv->CallVoidMethod(connObj, setDoOutMid, JNI_TRUE);
        jobject osObj = threadEnv->CallObjectMethod(connObj, getOutStreamMid);
        if (osObj && !threadEnv->ExceptionCheck()) {
            jclass osCls = threadEnv->GetObjectClass(osObj);
            jmethodID writeMid = threadEnv->GetMethodID(osCls, "write", "([B)V");
            jmethodID flushMid = threadEnv->GetMethodID(osCls, "flush", "()V");
            jmethodID closeOsMid = threadEnv->GetMethodID(osCls, "close", "()V");

            jbyteArray byteArr = threadEnv->NewByteArray(static_cast<jsize>(body.size()));
            threadEnv->SetByteArrayRegion(byteArr, 0, static_cast<jsize>(body.size()),
                                          reinterpret_cast<const jbyte*>(body.data()));
            threadEnv->CallVoidMethod(osObj, writeMid, byteArr);
            threadEnv->CallVoidMethod(osObj, flushMid);
            threadEnv->CallVoidMethod(osObj, closeOsMid);

            threadEnv->DeleteLocalRef(byteArr);
            threadEnv->DeleteLocalRef(osCls);
            threadEnv->DeleteLocalRef(osObj);
        }
    }

    jint responseCode = threadEnv->CallIntMethod(connObj, getRespCodeMid);
    if (threadEnv->ExceptionCheck()) {
        outError = "HttpURLConnection getResponseCode exception";
        threadEnv->CallVoidMethod(connObj, disconnectMid);
        threadEnv->DeleteLocalRef(connObj);
        clearAndDetach();
        return false;
    }

    jobject streamObj = nullptr;
    if (responseCode >= 200 && responseCode < 300) {
        streamObj = threadEnv->CallObjectMethod(connObj, getInStreamMid);
    } else {
        streamObj = threadEnv->CallObjectMethod(connObj, getErrStreamMid);
    }

    if (streamObj && !threadEnv->ExceptionCheck()) {
        jfieldID utf8Fid = threadEnv->GetStaticFieldID(charsetCls, "UTF_8", "Ljava/nio/charset/Charset;");
        jobject utf8Obj = threadEnv->GetStaticObjectField(charsetCls, utf8Fid);

        jmethodID isrCtor = threadEnv->GetMethodID(isrCls, "<init>", "(Ljava/io/InputStream;Ljava/nio/charset/Charset;)V");
        jobject isrObj = threadEnv->NewObject(isrCls, isrCtor, streamObj, utf8Obj);

        jmethodID brCtor = threadEnv->GetMethodID(brCls, "<init>", "(Ljava/io/Reader;)V");
        jobject brObj = threadEnv->NewObject(brCls, brCtor, isrObj);

        jmethodID readLineMid = threadEnv->GetMethodID(brCls, "readLine", "()Ljava/lang/String;");
        jmethodID closeBrMid = threadEnv->GetMethodID(brCls, "close", "()V");

        while (true) {
            jstring lineObj = static_cast<jstring>(threadEnv->CallObjectMethod(brObj, readLineMid));
            if (!lineObj || threadEnv->ExceptionCheck()) break;
            const char* lineChars = threadEnv->GetStringUTFChars(lineObj, nullptr);
            if (lineChars) {
                outResponse.append(lineChars);
                threadEnv->ReleaseStringUTFChars(lineObj, lineChars);
            }
            threadEnv->DeleteLocalRef(lineObj);
        }

        threadEnv->CallVoidMethod(brObj, closeBrMid);
        threadEnv->DeleteLocalRef(brObj);
        threadEnv->DeleteLocalRef(isrObj);
        threadEnv->DeleteLocalRef(utf8Obj);
        threadEnv->DeleteLocalRef(streamObj);
    }

    threadEnv->CallVoidMethod(connObj, disconnectMid);
    threadEnv->DeleteLocalRef(connObj);
    clearAndDetach();

    if (responseCode < 200 || responseCode >= 300) {
        outError = "HTTP status " + std::to_string(responseCode);
        return false;
    }
    return true;

#else
    CURL* curl = curl_easy_init();
    if (!curl) {
        outError = "curl_easy_init failed";
        return false;
    }

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, fullUrl.c_str());
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, config_.requestTimeoutSec);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &outResponse);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    } else if (method != "GET") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
        if (!body.empty()) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
        }
    }

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);

    if (res != CURLE_OK) {
        outError = curl_easy_strerror(res);
        curl_easy_cleanup(curl);
        return false;
    }

    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (httpCode < 200 || httpCode >= 300) {
        outError = "HTTP status " + std::to_string(httpCode);
        return false;
    }
    return true;
#endif
}

void NetworkSocialManager::pushEvent(SocialEvent&& ev) {
    std::lock_guard<std::mutex> lock(eventsMutex_);
    eventQueue_.push(std::move(ev));
}

void NetworkSocialManager::pollIncomingEvents(std::vector<SocialEvent>& outEvents) {
    outEvents.clear();
    std::lock_guard<std::mutex> lock(eventsMutex_);
    while (!eventQueue_.empty()) {
        outEvents.push_back(std::move(eventQueue_.front()));
        eventQueue_.pop();
    }
}

std::string NetworkSocialManager::jsonEscape(const std::string& s) {
    std::ostringstream oss;
    for (char c : s) {
        switch (c) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\n': oss << "\\n";  break;
            case '\r': oss << "\\r";  break;
            case '\t': oss << "\\t";  break;
            default:   oss << c;        break;
        }
    }
    return oss.str();
}

std::string NetworkSocialManager::urlEncode(const std::string& s) {
    std::ostringstream oss;
    oss << std::hex << std::uppercase;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << c;
        } else {
            oss << '%' << std::setw(2) << std::setfill('0') << static_cast<int>(c);
        }
    }
    return oss.str();
}

std::string NetworkSocialManager::sanitizePathSegment(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '_' || c == '-') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out.push_back('_');
        }
    }
    return out.empty() ? "default" : out;
}

std::vector<UserProfile> NetworkSocialManager::parseUsersJson(const std::string& json) {
    std::vector<UserProfile> users;
    for (const auto& entry : splitJsonEntries(json)) {
        const std::string& key = entry.first;
        const std::string& obj = entry.second;
        UserProfile u;
        if (!extractJsonString(obj, "username", u.username)) {
            u.username = key;
        }
        extractJsonString(obj, "password_hash", u.passwordHashHex);
        extractJsonString(obj, "ip", u.endpoint.ip);
        extractJsonUint16(obj, "port", u.endpoint.port);
        extractJsonBool(obj, "online", u.online);
        if (!u.username.empty()) {
            users.push_back(std::move(u));
        }
    }
    return users;
}

std::vector<PublicGroup> NetworkSocialManager::parseGroupsJson(const std::string& json) {
    std::vector<PublicGroup> groups;
    for (const auto& entry : splitJsonEntries(json)) {
        const std::string& key = entry.first;
        const std::string& obj = entry.second;
        PublicGroup g;
        if (!extractJsonString(obj, "id", g.id)) {
            g.id = key;
        }
        extractJsonString(obj, "name", g.name);
        extractJsonString(obj, "description", g.description);
        extractJsonSizeT(obj, "member_count", g.memberCount);
        if (!g.name.empty() || !g.id.empty()) {
            groups.push_back(std::move(g));
        }
    }
    return groups;
}

std::vector<CloudChatMessage> NetworkSocialManager::parseCloudMessagesJson(const std::string& json) {
    std::vector<CloudChatMessage> msgs;
    for (const auto& entry : splitJsonEntries(json)) {
        const std::string& key = entry.first;
        const std::string& obj = entry.second;
        CloudChatMessage m;
        m.id = key;
        extractJsonString(obj, "sender", m.sender);
        extractJsonString(obj, "text", m.text);
        extractJsonString(obj, "tag", m.tag);
        extractJsonInt64(obj, "timestamp", m.timestamp);
        if (!m.text.empty() || !m.sender.empty()) {
            msgs.push_back(std::move(m));
        }
    }
    std::sort(msgs.begin(), msgs.end(), [](const CloudChatMessage& a, const CloudChatMessage& b) {
        if (a.timestamp != b.timestamp) return a.timestamp < b.timestamp;
        return a.id < b.id;
    });
    return msgs;
}

} // namespace engine::net