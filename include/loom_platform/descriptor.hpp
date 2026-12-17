/** @file descriptor.hpp
 * @brief 无运行时依赖的能力描述。发布、审阅、调用与输出共用同一套字段语义。
 */
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

namespace loom::platform {
/** @brief Number 接受整数与有限双精度数，其余类型均精确匹配。 */
enum class FieldType { String, Integer, Number, Boolean };
using Scalar = std::variant<std::string, std::int64_t, double, bool>;
using Fields = std::map<std::string, Scalar>;

/** @brief 可选字段允许缺省，不允许用空值替代。 */
struct Field {
    std::string name;
    FieldType type = FieldType::String;
    bool required = true;

    /** @brief 只检查字段值，不进行字符串解析或布尔到数字的隐式转换。 */
    bool accepts(const Scalar& value) const
    {
        switch (type) {
        case FieldType::String:
            return std::holds_alternative<std::string>(value);
        case FieldType::Integer:
            return std::holds_alternative<std::int64_t>(value);
        case FieldType::Number:
            if (const auto* real = std::get_if<double>(&value)) return std::isfinite(*real);
            return std::holds_alternative<std::int64_t>(value);
        case FieldType::Boolean:
            return std::holds_alternative<bool>(value);
        }
        return false;
    }

    /** @brief 必填性也属于审阅的协议内容。 */
    friend bool operator==(const Field& a, const Field& b)
    {
        return a.name == b.name && a.type == b.type && a.required == b.required;
    }
};
using Schema = std::vector<Field>;

/** @brief 能力对业务数据或外部系统产生的效果，供申请者审阅。 */
enum class EffectKind { Read, Write, External };
/** @brief 两种模式都可异步完成，只有 Tracked 需要任务服务。 */
enum class Execution { Direct, Tracked };

/** @brief 扁平的业务契约。版本依次为主、次、修订。直接调用同样需要审批和真实完成回执。 */
struct CapabilityDescriptor {
    std::string id;
    std::array<std::uint32_t, 3> version{};
    std::string description;
    Schema inputSchema, outputSchema;
    EffectKind effect = EffectKind::Read;
    std::vector<std::string> permissions;
    Execution execution = Execution::Direct;

    /** @brief 授权绑定完整声明，不能只凭同名或版本号复用。 */
    friend bool operator==(const CapabilityDescriptor& a, const CapabilityDescriptor& b)
    {
        return std::tie(a.id, a.version, a.description, a.inputSchema, a.outputSchema, a.effect, a.permissions, a.execution)
            == std::tie(b.id, b.version, b.description, b.inputSchema, b.outputSchema, b.effect, b.permissions, b.execution);
    }
};

/** @brief 发布时一次验证字段、权限和标识，避免同名字段覆盖原声明。 */
inline bool valid(const CapabilityDescriptor& d)
{
    const auto identifier = [](std::string_view name) {
        return !name.empty() && name.size() <= 64 &&
            name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.")
                == std::string_view::npos;
    };
    const auto schema = [&](const Schema& fields) {
        if (fields.size() > 32) return false;
        std::set<std::string_view> names;
        for (const auto& field : fields)
            if (!identifier(field.name) || !names.insert(field.name).second ||
                field.type < FieldType::String || field.type > FieldType::Boolean) return false;
        return true;
    };
    if (!identifier(d.id) || !d.version[0] || d.description.size() > 2048 ||
        d.effect < EffectKind::Read || d.effect > EffectKind::External ||
        (d.execution != Execution::Direct && d.execution != Execution::Tracked) ||
        d.permissions.empty() || d.permissions.size() > 32) return false;
    std::set<std::string_view> names;
    for (const auto& permission : d.permissions)
        if (!identifier(permission) || !names.insert(permission).second) return false;
    return schema(d.inputSchema) && schema(d.outputSchema);
}

/** @brief 对已验证的声明匹配输入或输出。拒绝额外字段、非有限数字和超过 64 KiB 的标量载荷。 */
inline bool matches(const Schema& schema, const Fields& fields)
{
    if (fields.size() > schema.size()) return false;
    std::size_t present = 0, remaining = 65536;
    for (const auto& field : schema) {
        const auto it = fields.find(field.name);
        if (it == fields.end()) {
            if (field.required) return false;
            continue;
        }
        ++present;
        const auto& value = it->second;
        if (!field.accepts(value)) return false;
        const auto* text = std::get_if<std::string>(&value);
        const auto bytes = text ? text->size() : (std::holds_alternative<bool>(value) ? 1u : 8u);
        if (bytes > remaining) return false;
        remaining -= bytes;
    }
    return present == fields.size();
}
} // namespace loom::platform
