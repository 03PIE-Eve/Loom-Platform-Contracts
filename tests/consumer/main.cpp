/** @file main.cpp
 * @brief 确认仅链接安装后的契约即可声明服务和访问匹配版本的 Core。
 */
#include <loom_platform/contracts.hpp>
#include <plugin_runtime/build_info.hpp>
#include <set>

/** @brief 所有入口均只使用公开类型，不能依赖服务工厂或可选数据库。 */
int main()
{
    using namespace loom::platform;
    const auto keys = {capabilityKey, permissionKey, consentKey, taskKey, storageKey, traceKey};
    std::set<pr::ServiceKey> distinct;
    for (const auto& key : keys)
        if (key.interfaceMajor != 1 || !distinct.insert(key).second) return 1;
    const auto consent = pr::ServiceRequirement::of<Consent>(consentKey);
    if (consent.type != typeid(Consent)) return 1;
    const auto request = pr::ServiceRequirement::of<Capabilities>(capabilityKey);
    return pr::buildInfo().version == "1.0.0" && request.type == typeid(Capabilities) ? 0 : 1;
}
