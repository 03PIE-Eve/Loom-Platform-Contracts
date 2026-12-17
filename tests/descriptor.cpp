/** @file descriptor.cpp
 * @brief 不依赖服务实现或宿主，检查字段表示、声明合法性和精确审阅边界。
 */
#include <loom_platform/descriptor.hpp>
#include <limits>
#include <stdexcept>

namespace {
using namespace loom::platform;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

const CapabilityDescriptor descriptor{
    "document.export", {1, 0, 0}, "Export document",
    {{"id"}, {"pages", FieldType::Integer, false}, {"scale", FieldType::Number, false},
     {"preview", FieldType::Boolean, false}}, {{"file"}}, EffectKind::Write, {"document.write"}, Execution::Tracked};

/** @brief 验证发布限制，且审批比较能识别单个字段的语义变化。 */
void declarations()
{
    CHECK(valid(descriptor));
    auto changed = descriptor;
    changed.inputSchema[1].required = true;
    CHECK(valid(changed) && !(changed == descriptor));
    changed.inputSchema.push_back({"id"});
    CHECK(!valid(changed));
    changed = descriptor;
    changed.permissions.push_back("document.write");
    CHECK(!valid(changed));
    changed = descriptor;
    changed.outputSchema.front().name = "bad name";
    CHECK(!valid(changed));
    changed = descriptor;
    changed.version[0] = 0;
    CHECK(!valid(changed));
    changed = descriptor;
    changed.inputSchema[0].type = static_cast<FieldType>(99);
    CHECK(!valid(changed));
    changed = descriptor;
    changed.inputSchema.clear();
    for (int i = 0; i < 32; ++i) changed.inputSchema.push_back({std::to_string(i)});
    CHECK(valid(changed));
    changed.inputSchema.push_back({"overflow"});
    CHECK(!valid(changed));
}

/** @brief 区分可选与必填、布尔与整数，按整个对象的载荷总量计费。 */
void values()
{
    const auto& schema = descriptor.inputSchema;
    CHECK(matches(schema, {{"id", "doc"}}));
    CHECK(matches(schema, {{"id", "doc"}, {"pages", 7}, {"scale", 1.5}, {"preview", false}}));
    CHECK(matches(schema, {{"id", "doc"}, {"scale", std::int64_t{42}}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"scale", true}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"pages", 7.0}}));
    CHECK(!matches(schema, {{"pages", 1}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"extra", true}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"pages", "7"}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"preview", 1}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"scale", std::numeric_limits<double>::infinity()}}));
    CHECK(!matches(schema, {{"id", "doc"}, {"scale", std::numeric_limits<double>::quiet_NaN()}}));
    Fields full{{"id", std::string(65528, 'x')}, {"pages", std::int64_t{1}}};
    CHECK(matches(schema, full));
    full.emplace("preview", true);
    CHECK(!matches(schema, full));
    CHECK(matches({}, {}) && !matches({}, full));
}
} // namespace

/** @brief 即使启用发布构建也保留全部断言。 */
int main()
{
    declarations();
    values();
}
