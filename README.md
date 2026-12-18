# Loom Platform Contracts

## P1-1 设计决定

原型把服务类型、工厂和存储路径放在同一个工程，能力参数只接受必填字符串。直接复制头文件会导致发现、审批与执行对字段含义的判断不一致。首版采用独立的 C++17 头文件包，集中定义服务键、数据和字段规则。实现、数据库、审批入口和工具适配留在服务仓，平台与业务消费者均只依赖公开 Core。删除原型中的同名声明，不保留旧签名。

包版本按三段编号精确匹配。服务键中的主版本决定可绑定的接口。每一项业务能力单独声明主、次、修订版本，主版本从 1 开始。一次发布还会获得唯一的运行时修订编号，即使重新发布相同版本也需重新审阅。包版本、接口主版本和发布编号分别校验。

## 消费方式

1.2.0 用于 Loom 2.2.0（工作台契约 9）和 PluginRuntime 1.0.0。五项服务及 Consent 的公开声明保持不变，接口主版本仍为 1。升级时请用同一套 SDK 重新编译所有原生提供方和消费方。Loom 2.1.0（契约 8）请继续使用 [1.1.0](https://github.com/03PIE-Eve/Loom-Platform-Contracts/releases/tag/v1.1.0) 和 PluginRuntime 0.5.0。

从 [1.2.0 发行页](https://github.com/03PIE-Eve/Loom-Platform-Contracts/releases/tag/v1.2.0) 下载 ZIP 并核对 SHA-256，解压后的目录可直接作为安装前缀。也可按下面的命令从源码安装。

需要 CMake 3.21 及以上。下列命令只构建协议测试、安装头文件和 CMake 配置，无需 Qt、SQLite、AI 或宿主工程。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/out"
```

业务插件在 CMake 前缀路径中加入上述安装目录和 PluginRuntime SDK 1.0.0，直接声明依赖。

```cmake
find_package(LoomPlatformContracts 1.2.0 EXACT CONFIG REQUIRED)
target_link_libraries(my_plugin PRIVATE Loom::Contracts)
```

[外部工程](tests/consumer)只链接安装包。Windows 在匹配的 MSVC x64 开发终端使用正式 SDK，运行时将 SDK 的 bin 目录加入 PATH。Linux 的便携测试可使用Loom v2.2.0 源码构建公开 Core。

```sh
cmake -S tests/consumer -B build/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DLOOM_SOURCE="$PWD/../Loom" -DCMAKE_PREFIX_PATH="$PWD/out"
cmake --build build/consumer --parallel 3
ctest --test-dir build/consumer --output-on-failure
```

## 数据与版本

[descriptor.hpp](include/loom_platform/descriptor.hpp) 可独立使用。输入和输出各限 32 个不同名称的字段，字段默认必填，可选字段允许省略。拒绝未知键、错误类型和非有限浮点数。String 使用字符串，Integer 使用有符号 64 位整数，Number 接受整数和有限双精度数，Boolean 只接受布尔值。每个对象的标量载荷最多 64 KiB，字符串按字节、布尔按 1 字节、数字按 8 字节计。审批按原值和原类型比较。

能力、权限和字段标识使用 1 至 64 个 ASCII 字母、数字、点、短横线或下划线。权限为 1 至 32 个不同标识，描述最多 2,048 字节。发布方提交描述时用 valid 校验，执行方用 matches 对照已验证的声明。Direct 和 Tracked 都经审批，只有 Tracked 要求任务记录、进度与取消。

[contracts.hpp](include/loom_platform/contracts.hpp) 是五个同进程服务及用户确认入口的唯一声明。消费者通过 Core 的类型化键绑定，跨代重新获取引用。接口或数据布局发生不兼容变更时提升相关接口主版本并重编所有参与方。契约包不承诺跨工具链 ABI。

| 服务 | 使用约定 |
| --- | --- |
| Capabilities | 先审阅后调用。调用必须通过 ServiceRef::invoke 保持租约，任务成功后才能读取回执结果。 |
| Permission | 仅提供一次性核销。批准权由可信审批方持有。 |
| Consent | 经 ServiceRef::invoke 请求用户确认。只在成功后读出一次性编号，发起者本代可在使用前撤回。 |
| Tasks | 只查询和取消本实例本代的任务。申请取消后以真实终态为准。 |
| Traces | 只读阶段记录。订阅者持有事件作用域，事件不含业务载荷。 |
| Storage | 命名空间由装配方绑定。修订 0 代表新建，整批条件写入全部成功或全部回滚。 |

## P1-2 用户确认边界

独立原生调用方无法取得装配方的私有审批句柄。把签发函数公开给业务插件会让调用方自行批准。
保留原有核销接口，增加独立的用户确认请求。请求方提供自己的活动上下文与待审阅快照，
只有可信审批实现能作出决定。撤回只能作用于本实例本代尚未核销的批准。
确认界面、批准账本与授权策略留在实现仓。独立调用方无需获得装配端的私有句柄。

## 发布

安装目录是唯一打包来源。验证工作流解压 ZIP 后构建外部工程，避免源码测试与交付内容不一致。将 `v<项目版本>` 草稿指向 main 的完整提交，再手动运行 Verify contracts。只有独立的交接作业可写入匹配的草稿。复核 ZIP 和摘要后再公开版本。
