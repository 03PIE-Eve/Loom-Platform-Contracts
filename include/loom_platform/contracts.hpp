/** @file contracts.hpp
 * @brief 可信同进程服务契约。所有服务调用与任务反馈都在 Loom 调度器所属线程执行。
 */
#pragma once
#include "descriptor.hpp"
#include <plugin_runtime/instance.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace loom::platform {
namespace pr = plugin_runtime;
inline const pr::ServiceKey permissionKey{"loom.platform.permission", 1};
inline const pr::ServiceKey consentKey{"loom.platform.consent", 1};
inline const pr::ServiceKey capabilityKey{"loom.platform.capability", 1};
inline const pr::ServiceKey taskKey{"loom.platform.tasks", 1};
inline const pr::ServiceKey traceKey{"loom.platform.observability", 1};
inline const pr::ServiceKey storageKey{"loom.platform.storage", 1};

/** @brief 目录中的一次发布。相同名称换代后具有新的标识。 */
struct Registration {
    CapabilityDescriptor descriptor;
    pr::OperationId revision;
};

/** @brief 提交给可信审批方的快照。调用时重新从当前上下文生成，不信任外部传入的身份。 */
struct Proposal {
    pr::ContextIdentity actor;
    Registration capability;
    Fields input;
};

/** @brief 请求用户确认，业务方不能自行指定审批结果。 */
struct Consent {
    /** @brief 确认中的交互资源归提供方持有。 */
    virtual ~Consent() = default;
    /** @brief 通过 ServiceRef::invoke 提交本代请求。传入空编号，仅明确同意并成功完成后可读。 */
    virtual pr::Task<void> request(pr::Context actor, Proposal proposal, std::shared_ptr<pr::OperationId> grant) = 0;
    /** @brief 仅发起者本代可撤回尚未核销的批准。已执行的效果不回滚。 */
    virtual bool withdraw(const pr::Context& actor, pr::OperationId grant) = 0;
};

/** @brief 供目录核销一次性批准。签发权由可信审批实现私有持有。 */
struct Permission {
    /** @brief 由提供者随插件退役释放。 */
    virtual ~Permission() = default;
    /** @brief 核对当前动作与批准的全部字段，成功后不能重用该授权。 */
    virtual bool consume(pr::OperationId grant, const Proposal& actual) = 0;
};

/** @brief 业务操作的真实执行阶段，取消请求与实际终态分离。 */
enum class JobState { Running, Cancelling, Completed, Cancelled, Failed };

/** @brief 只读任务进度，成功后百分比为 100。 */
struct JobSnapshot {
    pr::OperationId id;
    JobState state;
    unsigned percent;
};

/** @brief 队列工作期间传给业务提供者的有限权限。 */
struct Progress {
    pr::CancellationToken cancellation;
    std::function<bool(unsigned)> report;
};

/** @brief 由提交者保存到实际工作完成。重复完成无效。 */
struct Job {
    Progress progress;
    std::function<void(JobState)> settle;
};

/** @brief 管理只属于发起实例当前代次的任务。 */
struct Tasks {
    /** @brief 由插件拥有任务记录。 */
    virtual ~Tasks() = default;
    /** @brief 创建任务并返回生产方的完成句柄。 */
    virtual pr::Result<Job> begin(const pr::Context& actor, pr::OperationId id) = 0;
    /** @brief 读取本代任务，跨代或其他实例的任务不可见。 */
    virtual std::optional<JobSnapshot> inspect(const pr::Context& actor, pr::OperationId id) const = 0;
    /** @brief 发布协作式取消意图，业务完成前保持 Cancelling。 */
    virtual bool cancel(const pr::Context& actor, pr::OperationId id) = 0;
};

/** @brief 观察阶段。拒绝、未通过输出校验、迟到与主动取消分别记录。 */
enum class Stage { Denied, Started, Completed, Failed, Cancelled, Stale };

/** @brief 只通知操作、主体、能力与阶段，不传递载荷和授权编号。 */
struct TraceRecord {
    pr::OperationId operation;
    pr::ContextIdentity actor;
    std::string capability;
    Stage stage;
};

/** @brief 供可信插件使用的有界诊断记录服务。 */
struct Traces {
    /** @brief 退役时释放内存中的记录。 */
    virtual ~Traces() = default;
    /** @brief 返回按时间排序的近期记录副本。 */
    virtual std::vector<TraceRecord> recent() const = 0;
};

/** @brief 业务服务使用异步引用受管调用，完成后不得继续写入输出。 */
struct Endpoint {
    /** @brief 服务对象由声明它的实例拥有。 */
    virtual ~Endpoint() = default;
    /** @brief 返回真实完成任务。只有 Tracked 传入进度及取消令牌，直接调用传入空值。 */
    virtual pr::Task<void> run(Fields input, std::optional<Progress> progress,
                               std::shared_ptr<Fields> output) = 0;
};

/** @brief 接单时发布操作编号。仅调用任务成功完成后读出结果。 */
struct Receipt {
    pr::OperationId operation;
    Fields result;
};

/** @brief 能力目录及受控调用入口。 */
struct Capabilities {
    /** @brief 托管服务生命周期由 Core 控制。 */
    virtual ~Capabilities() = default;
    /** @brief 由可选发布插件登记。发布者退役时自动撤销。 */
    virtual pr::Result<void> publish(pr::Context publisher, CapabilityDescriptor descriptor,
                                     pr::ServiceRef<Endpoint> endpoint) = 0;
    /** @brief 逐条同步通知，监听器随订阅实例的本代退出。观察失败不能改变业务终态。 */
    virtual pr::Result<pr::EffectToken> observe(const pr::Context& owner,
                                               std::function<void(const TraceRecord&)> listener) = 0;
    /** @brief 发现活动能力。返回的描述不授予调用权。 */
    virtual std::vector<Registration> list() const = 0;
    /** @brief 生成经过字段校验的本次请求，供用户审阅。 */
    virtual pr::Result<Proposal> prepare(const pr::Context& actor, const std::string& id, Fields input) const = 0;
    /** @brief 必须经 ServiceRef::invoke 调用。核销授权，持有业务租约直至任务真实结束。 */
    virtual pr::Task<void> call(pr::Context actor, std::string id, Fields input, pr::OperationId grant,
                                std::shared_ptr<Receipt> receipt) = 0;
};

/** @brief 一个已提交版本，修订从 1 开始。 */
struct Value {
    std::uint64_t revision;
    std::string bytes;
};

/** @brief 比较后写入，expected 为零时只允许新建。 */
struct Mutation {
    std::string key;
    std::uint64_t expected;
    std::string bytes;
};

/** @brief 供已登记业务插件使用的事务接口。每个命名空间独立维护键和值。 */
struct Storage {
    /** @brief 服务排空后关闭连接。 */
    virtual ~Storage() = default;
    /** @brief 返回原始字节与修订，空值表示键不存在。 */
    virtual pr::Result<std::optional<Value>> read(const pr::Context& owner, const std::string& key) const = 0;
    /** @brief 整批写入，存在任一版本冲突时全部回滚。 */
    virtual pr::Result<void> commit(const pr::Context& owner, const std::vector<Mutation>& changes) = 0;
};
} // namespace loom::platform
