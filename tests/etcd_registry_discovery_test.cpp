#include "im/etcd/discovery.h"
#include "im/etcd/registry.h"

#include <gtest/gtest.h>

#include <etcd/Client.hpp>
#include <etcd/Response.hpp>

#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace {

constexpr const char* kEtcdHost = "http://127.0.0.1:2379";
constexpr const char* kTestBaseDir = "/service/etcd_test";

bool IsEtcdAvailable() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    return response.is_ok();
} // IsEtcdAvailable：探测本地 Etcd 是否可达

void CleanupTestKeys() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    if (!response.is_ok()) {
        return;
    }
    for (const auto& key : response.keys()) {
        client.rm(key).get();
    }
} // CleanupTestKeys：删除测试目录下可能残留的 key

template <typename Predicate>
bool WaitUntil(const Predicate& predicate, std::chrono::seconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
} // WaitUntil：轮询等待条件成立或超时返回

// CallbackRecorder：线程安全地记录 Discovery 的上下线回调
class CallbackRecorder {
public:
    void OnOnline(const std::string& key, const std::string& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _online[key] = value;
    } // OnOnline：记录上线事件

    void OnOffline(const std::string& key, const std::string& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _offline[key] = value;
    } // OnOffline：记录下线事件

    bool HasOnline(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _online.count(key) != 0;
    } // HasOnline：判断是否已收到指定 key 的上线事件

    bool HasOffline(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _offline.count(key) != 0;
    } // HasOffline：判断是否已收到指定 key 的下线事件

    std::string OnlineValue(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        const auto it = _online.find(key);
        return it == _online.end() ? std::string() : it->second;
    } // OnlineValue：返回指定 key 的上线 value

private:
    mutable std::mutex _mutex;
    std::map<std::string, std::string> _online;
    std::map<std::string, std::string> _offline;
};

TEST(EtcdRegistryDiscoveryTest, RegistersAndDiscoveryListsExistingKey) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    const std::string key = std::string(kTestBaseDir) + "/instance1";
    const std::string value = "127.0.0.1:10001";
    {
        im::etcd::Registry registry(kEtcdHost);
        ASSERT_TRUE(registry.Register(key, value));

        CallbackRecorder recorder;
        im::etcd::Discovery discovery(
            kEtcdHost, kTestBaseDir,
            [&recorder](const std::string& k, const std::string& v) { recorder.OnOnline(k, v); },
            [&recorder](const std::string& k, const std::string& v) { recorder.OnOffline(k, v); });

        // 全量 ls 应立刻发现已注册的 key
        EXPECT_TRUE(recorder.HasOnline(key));
        EXPECT_EQ(recorder.OnlineValue(key), value);
    }
    CleanupTestKeys();
} // RegistersAndDiscoveryListsExistingKey：验证注册后 Discovery 全量发现

TEST(EtcdRegistryDiscoveryTest, ReceivesOnlineEventForLateRegistration) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    CallbackRecorder recorder;
    im::etcd::Discovery discovery(
        kEtcdHost, kTestBaseDir,
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOnline(k, v); },
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOffline(k, v); });

    const std::string key = std::string(kTestBaseDir) + "/instance2";
    im::etcd::Registry registry(kEtcdHost);
    ASSERT_TRUE(registry.Register(key, "127.0.0.1:10002"));

    // Watch 增量应收到新注册的上线事件
    EXPECT_TRUE(WaitUntil([&recorder, &key]() { return recorder.HasOnline(key); },
                          std::chrono::seconds(5)));

    CleanupTestKeys();
} // ReceivesOnlineEventForLateRegistration：验证 Watch 能收到注册后的上线事件

TEST(EtcdRegistryDiscoveryTest, ReceivesOfflineEventAfterLeaseCancelled) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    CallbackRecorder recorder;
    im::etcd::Discovery discovery(
        kEtcdHost, kTestBaseDir,
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOnline(k, v); },
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOffline(k, v); });

    const std::string key = std::string(kTestBaseDir) + "/instance3";
    {
        im::etcd::Registry registry(kEtcdHost);
        ASSERT_TRUE(registry.Register(key, "127.0.0.1:10003"));
        ASSERT_TRUE(WaitUntil([&recorder, &key]() { return recorder.HasOnline(key); },
                              std::chrono::seconds(5)));
        // 离开作用域析构 Registry，撤销租约后 key 应立即删除
    }

    // 应收到下线事件
    EXPECT_TRUE(WaitUntil([&recorder, &key]() { return recorder.HasOffline(key); },
                          std::chrono::seconds(5)));

    CleanupTestKeys();
} // ReceivesOfflineEventAfterLeaseCancelled：验证租约撤销后收到下线事件

} // namespace
