# Rime构建依赖

本输入法通过`../cmake/RimeDependency.cmake`编译本目录内的源码。CMake目标使用本输入法的前缀，版本与原有构建固定版本一致。

|目录|项目|版本或提交|许可文件|
|---|---|---|---|
|librime|rime/librime|1.17.0|`librime/LICENSE`|
|boost|Boost|1.89.0|`boost/LICENSE_1_0.txt`|
|yaml-cpp|jbeder/yaml-cpp|`2f86d13775d119edbb69af52e5f566fd65c6953b`|`yaml-cpp/LICENSE`|
|leveldb|google/leveldb|`99b3c03b3284f5886f9ef9a4ef703d57373e61be`|`leveldb/LICENSE`|
|marisa-trie|s-yata/marisa-trie|`3e87d53b78e15f2f43783d5e376561a8c9722051`|`marisa-trie/COPYING.md`|
|opencc|BYVoid/OpenCC|`556ed22496d650bd0b13b6c163be9814637970ae`|`opencc/LICENSE`|

Boost保留Windows x64 MSVC构建采用的传递头文件，以及C++格式检查器使用libclang解析IME源码时读取的6个头文件。OpenCC在`opencc/deps`中保留RapidJSON 1.1.0和Darts-clone 0.32头文件，yaml-cpp保留编译浮点数格式化代码使用的Dragonbox头文件。内嵌头文件保留原始版权和许可。