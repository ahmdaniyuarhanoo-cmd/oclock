// network_social.hpp
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using SocketHandle = SOCKET;
    constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/types.h>
    #include <unistd.h>
    using SocketHandle = int;
    constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace engine::net {

// حساب بصمة FNV-1a بطول 64-بت مدمج
constexpr uint64_t fnv1a64(const char* data, std::size_t len) noexcept {
    constexpr uint64_t kOffsetBasis = 14695981039346656037ULL;
    constexpr uint64_t kPrime       = 1099511628211ULL;

    uint64_t hash = kOffsetBasis;
    for (std::size_t i = 0; i < len; ++i) {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(data[i]));
        hash *= kPrime;
    }
    return hash;
}

inline uint64_t fnv1a64(const std::string& str) noexcept {
    return fnv1a64(str.data(), str.size());
}

std::string fnv1a64Hex(const std::string& input);

struct PeerEndpoint {
    std::string ip;
    uint16_t port = 0;
};

struct UserProfile {
    std::string username;
    std::string passwordHashHex;
    PeerEndpoint endpoint;
    bool online = false;
};

struct PublicGroup {
    std::string id;
    std::string name;
    std::string description;
    std::size_t memberCount = 0;
};

struct CloudChatMessage {
    std::string id;
    std::string sender;
    std::string text;
    std::string tag;
    int64_t timestamp = 0;
};

enum class SocialEventType {
    P2PChatMessage,
    RegisterResult,
    CreateGroupResult,
    SearchUsersResult,
    SearchGroupsResult,
    CloudMessagesResult,
    NetworkError
};

struct SocialEvent {
    SocialEventType type = SocialEventType::NetworkError;
    std::string senderUsername;
    std::string senderIp;
    uint16_t senderPort = 0;
    std::string payload;
    bool success = false;
    std::vector<UserProfile> users;
    std::vector<PublicGroup> groups;
    std::string cloudThreadId;
    std::vector<CloudChatMessage> cloudMessages;
};

struct NetworkSocialConfig {
    // مثال لرابط Firebase Realtime Database المجاني:
    // "https://your-project-id-default-rtdb.firebaseio.com"
    std::string registryBaseUrl;
    bool useFirebaseRest = true;
    uint16_t localUdpPort = 7777;
    std::string bindIp = "0.0.0.0";
    long requestTimeoutSec = 10;
};

class NetworkSocialManager {
public:
    NetworkSocialManager();
    ~NetworkSocialManager();

    NetworkSocialManager(const NetworkSocialManager&) = delete;
    NetworkSocialManager& operator=(const NetworkSocialManager&) = delete;

    bool start(const NetworkSocialConfig& config);
    void stop();
    bool isRunning() const noexcept { return running_.load(); }
    uint16_t localUdpPort() const noexcept { return config_.localUdpPort; }

    // 1. عمليات الدليل السحابي غير المتزامنة (Firebase REST / Custom REST)
    void registerUserAsync(const std::string& username,
                           const std::string& rawPassword,
                           const PeerEndpoint& publicEndpoint);

    void createPublicGroupAsync(const std::string& groupName,
                                const std::string& description,
                                std::size_t memberCount);

    void searchUsersAsync(const std::string& query);
    void searchPublicGroupsAsync(const std::string& query);

    // رسائل السحابة عبر /messages/<threadId>.json
    void sendCloudMessageAsync(const std::string& threadId,
                               const std::string& sender,
                               const std::string& text,
                               const std::string& tag,
                               int64_t timestamp);

    void fetchCloudMessagesAsync(const std::string& threadId);

    // 2. الدردشة المباشرة P2P عبر UDP غير المحجوب
    bool sendP2PMessage(const PeerEndpoint& target,
                        const std::string& senderUsername,
                        const std::string& message);

    // استدعاؤها من خيط اللعبة الرئيسي لجلب الأحداث الواردة
    void pollIncomingEvents(std::vector<SocialEvent>& outEvents);

private:
    void pushEvent(SocialEvent&& ev);
    void udpReceiveLoop();

    bool performHttpRequest(const std::string& method,
                            const std::string& pathAndQuery,
                            const std::string& body,
                            std::string& outResponse,
                            std::string& outError);

    bool initSocketLayer();
    void shutdownSocketLayer();
    bool openNonBlockingUdpSocket(const std::string& bindIp, uint16_t port);
    void closeUdpSocket();

    static std::string jsonEscape(const std::string& s);
    static std::string urlEncode(const std::string& s);
    static std::string sanitizePathSegment(const std::string& s);
    static std::string toUpperCopy(const std::string& s);
    static std::vector<UserProfile> parseUsersJson(const std::string& json);
    static std::vector<PublicGroup> parseGroupsJson(const std::string& json);
    static std::vector<CloudChatMessage> parseCloudMessagesJson(const std::string& json);

private:
    NetworkSocialConfig config_;
    std::atomic<bool> running_{false};
    std::atomic<bool> socketLayerReady_{false};

    SocketHandle udpSocket_ = kInvalidSocket;
    std::thread udpThread_;

    std::mutex bgThreadsMutex_;
    std::vector<std::thread> workerThreads_;

    std::mutex eventsMutex_;
    std::queue<SocialEvent> eventQueue_;
};

} // namespace engine::net