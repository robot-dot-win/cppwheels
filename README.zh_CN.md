[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/robot-dot-win/cppwheels)

cppwheels
=========

1. 项目概述
-----------

`cppwheels` 是一个基于 C++20 标准的头文件加源文件静态实用工具库。它沉淀了微型和小型项目中反复出现的可复用基础设施组件，对 C++ 标准库形成补充，且不引入 Boost、ICU 等重型第三方依赖。平台相关代码通过特性测试宏与条件编译隔离，保证库在不同编译器和操作系统之间可移植。

所有对外符号均位于 `cppwheels` 命名空间（另有少量专用子命名空间），实现细节隐藏在 `cppwheels::detail` 之下。

2. 目录结构
-----------

```
cppwheels/
├── CMakeLists.txt          # 顶层构建与安装规则
├── cmake/                  # 包配置与版本头模板
├── include/cppwheels/      # 公共头文件
├── src/                    # 编译进静态库的源文件
└── LICENSE                 # MIT 许可证
```

3. 模块
-------

| 头文件 | 职责 |
| --- | --- |
| `strext.hpp` | 字符串修剪、ASCII 大小写转换与忽略大小写比较（`ascii_iequals`）、分割（`splits`、`splitsv`）、分隔符缓存（`splitiv`）、替换（`replall`）、密码生成与校验 |
| `strjoin.hpp` | 惰性、零拷贝的字符串容器拼接，在支持时自动分发到 `std::views::join_with` |
| `utf8ext.hpp` | UTF-8/16/32 转换、UTF-8 校验与 BOM 处理、Windows 宽字符/ANSI 代码页桥接 |
| `algext.hpp` | 通用容器算法：成员判定、差集（`subContainer`）、并集、节点级转移（`mvtoContainer`） |
| `base64.hpp` | 编译期 Base64 编解码表与例程 |
| `cfgfile.hpp` | INI/CFG 风格配置的解析与写入，支持 section/key 访问 |
| `chronoext.hpp` | 时钟辅助、日期时间字符串格式化、超时（`TTimeout`）与 `TimeoutManager` |
| `htmlescape.hpp` | 面向 HTML 文本、属性、JavaScript、CSS 的上下文感知转义 |
| `httptools.hpp` | URL 百分号编码与解码辅助 |
| `httpurl.hpp` | URL 解析与查询串处理 |
| `ip4.hpp` | IPv4 地址与 CIDR 网络（`ip4`、`ip4net`）运算 |
| `ltuuid.hpp` | RFC 4122 UUID v4 生成与解析，支持 `std::format` |
| `mimenodes.hpp` | 零拷贝 MIME 结构解析（RFC 5322/2045/2046），提供节点树与头字段辅助函数 |
| `procext.hpp` | 跨平台子进程执行与逐行输出处理 |
| `qpcodec.hpp` | 无状态 Quoted-Printable 正文编解码（RFC 2045）与邮件头 Q 编码载荷编解码（RFC 2047），不依赖 locale |
| `version.hpp` | 编译期版本信息（构建时生成） |

4. 快速上手
-----------

通过限定路径包含公共头文件，并使用 `cppwheels` 命名空间：

```cpp
#include <cppwheels/ip4.hpp>
#include <cppwheels/strext.hpp>

cppwheels::ip4 address("192.168.1.1");
const auto tokens = cppwheels::splits("a, b, c", ',',
                                      cppwheels::split_option::trim);

// 不依赖 locale、对 UTF-8 安全的 ASCII 比较与大小写转换。
if (cppwheels::ascii_iequals("Content-Type", "content-type")) {
    const std::string lower = cppwheels::ascii_lower("HELLO"); // "hello"
}
```

5. CMake 集成
-------------

构建会导出 `cppwheels::cppwheels` 目标并安装包配置文件，使用方可以通过 `find_package` 引用：

```cmake
find_package(cppwheels REQUIRED)
target_link_libraries(my_app PRIVATE cppwheels::cppwheels)
```

也支持直接嵌入源码树：

```cmake
add_subdirectory(cppwheels)
target_link_libraries(my_app PRIVATE cppwheels::cppwheels)
```

6. 构建
-------

需要支持 C++20 的编译器和 CMake。可使用任意受支持的生成器配置和构建，例如 Ninja：

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

也可以安装静态库，头文件会安装到 `include/cppwheels/`，包配置文件安装到 `lib/cmake/cppwheels/`：

```sh
cmake --install build --prefix /desired/prefix
```

7. 许可证
---------

本项目采用 MIT 许可证，完整文本见 [LICENSE](LICENSE)。
