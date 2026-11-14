# EasyVROverlayUIEngine

EasyVROverlayUIEngine是一套用于SteamVR的公共VR界面引擎。应用通过C++或Python API创建窗口和控件，由独立的引擎进程完成VR显示、空间跟踪、控制器输入和键盘输入路由。

项目由引擎、原生接口库、语言API和独立应用组成。控件及输入法可以在应用侧扩展，多个应用共用同一个引擎进程。

## 功能

- 多窗口、多实例、模态窗口，以及窗口和控件事件。
- `label`、`button`、`textbox`、`combobox`、`listbox`、`grid`、`listview`、`treeview`、`checkbox`、`radiobutton`、`numericupdown`、`slider`、`progressbar`、`panel`、`scrollpanel`、`splitter`、`image`、`screen`、`tabcontrol`、`tabpage`、菜单和自定义绘图。
- 独立窗体设计器，使用`.easyvrui`设计文件，支持Python与C++代码导出。
- World、Head、Body、Left、Right参考对象，以及窗口相对定位。
- 双手激光、窗口正反面交互、侧握键六自由度移动和控制环旋转。
- 多行文本、文本选择、剪贴板、横纵滚动条和Tab焦点导航。
- 独立的虚拟键盘布局与IME进程，支持运行中切换。
- EasyVR拼音、EasyVR English和EasyVR日本語。
- 中文、英文、日文界面，默认跟随系统语言。
- 本机自动发现与远程TCP+TLS接入，支持IPv4和IPv6。

窗口采用三维位置和旋转，控件采用`left/top/width/height`逻辑坐标。`physical_scale`表示缩放倍数，1倍时每逻辑像素对应1毫米。颜色使用32位`0xRRGGBBAA`格式。

## 架构

|部分|职责|
|---|---|
|Engine|管理会话、VR表面、空间姿态、绘图执行和输入路由|
|engine_interface|在应用进程中维护窗口、控件、布局、命中、事件分发和绘图指令，提供静态库与DLL|
|API|将原生接口提供给C++和Python应用|
|App|实现Demo、Desktop、虚拟键盘布局和输入法|

属性读写在SDK本地完成，绘图指令在本地批量记录并提交。引擎绘制发生变化的内容，控制器跟踪和激光随SteamVR帧同步更新。应用退出或会话断开时，引擎清理其窗口和相关资源。

输入路径为“实体键盘或虚拟键盘→IME→应用SDK”。IME维护组合文本、候选和选词界面；引擎转发按键与提交文本，并处理输入路径切换时的事件排空。

## 目录

|路径|用途|
|---|---|
|`engine`|引擎源码、SteamVR动作清单、语言包和第三方依赖|
|`sdk/engine_interface`|原生接口库源码及静态库、DLL构建配置|
|`sdk/api/cpp`|独立C++接口头文件|
|`sdk/api/python`|Python接口、原生扩展绑定源码和依赖说明|
|`app/demo/cpp`|C++ Demo|
|`app/demo/python`|Python Demo|
|`app/desktop`|由快捷键唤出的Desktop应用|
|`app/task_manager`|应用、窗口列表及进程指标|
|`app/file_manager`|磁盘、目录浏览和应用启动|
|`app/form_designer`|窗体设计、属性编辑和代码导出|
|`app/layout/standard_104`|标准104键虚拟键盘|
|`app/ime/cn/easyvr_pinyin`|EasyVR拼音|
|`app/ime/en/easyvr_english`|EasyVR English|
|`app/ime/jp/easyvr_japanese`|EasyVR日本語|
|`docs`|引擎协议及API文档|

## 环境要求

- Windows x64、SteamVR和可用的VR头显。
- 支持Direct3D11的显卡。
- 支持C++20的MSVC工具链、Windows SDK、CMake3.24或以上版本，以及Ninja。
- 使用Python API时，需要CPython3.11或以上版本及匹配的x64原生扩展。

以下命令均在Visual Studio的x64 Native Tools命令提示符中执行，以仓库根目录为当前目录。首次构建中文、日文IME会下载固定版本的Rime及其构建依赖。

## 构建与部署

### 1. 构建原生接口库

生成文件和运行文件统一放在仓库外的`../build`中：

```cmd
set "BUILD_ROOT=%CD%\..\build"
set "SDK_ROOT=%BUILD_ROOT%\sdk-install"
set "RUNTIME_ROOT=%BUILD_ROOT%\runtime"

cmake -S sdk/engine_interface -B "%BUILD_ROOT%\sdk" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "%BUILD_ROOT%\sdk" --parallel
cmake --install "%BUILD_ROOT%\sdk" --prefix "%SDK_ROOT%"
```

同一次构建会生成`engine_interface_static.lib`、`engine_interface.lib`和`engine_interface.dll`。其中`engine_interface.lib`是DLL导入库。

应用默认链接静态库并使用静态CRT。应用改用DLL时，在其CMake配置中加入`-DEASYVR_API_LINK_SHARED=ON`，调用程序与DLL使用相同的动态CRT和构建配置。

### 2. 构建引擎

```cmd
cmake -S engine -B "%BUILD_ROOT%\engine" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "%BUILD_ROOT%\engine" --parallel
cmake -E copy_directory "%BUILD_ROOT%\engine\bin" "%RUNTIME_ROOT%\bin"
```

部署目录包含`easyvr_engine.exe`、`actions`和`languages`。

### 3. 构建应用

下面的循环构建C++ Demo、Desktop、虚拟键盘和三个IME，并安装到同一个运行目录：

```cmd
for %A in (demo/cpp desktop task_manager file_manager form_designer layout/standard_104 ime/en/easyvr_english ime/cn/easyvr_pinyin ime/jp/easyvr_japanese) do (
    cmake -S "app/%A" -B "%BUILD_ROOT%/app/%A" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DEASYVR_ENGINE_INTERFACE_ROOT=%SDK_ROOT%"
    cmake --build "%BUILD_ROOT%/app/%A" --parallel
    cmake --install "%BUILD_ROOT%/app/%A" --prefix "%RUNTIME_ROOT%"
)
```

直接粘贴到CMD时使用`%A`，保存成批处理文件时改用`%%A`。某一步报错时先修复该错误，再继续后续步骤。

应用通过`EASYVR_ENGINE_INTERFACE_ROOT`使用预编译库，通过`sdk/api/cpp`使用接口头文件。IME安装步骤同时部署Rime方案、词典和相关资源。采用DLL链接的应用还需将`%SDK_ROOT%\bin\engine_interface.dll`放到运行目录的`bin`中。

### 4. 启动

先启动SteamVR并确认头显、控制器可用，再执行：

```cmd
start "" "%RUNTIME_ROOT%\bin\easyvr_engine.exe"
start "" "%RUNTIME_ROOT%\bin\easyvr_demo_cpp.exe"
```

引擎启动后按配置加载layout和IME。Demo可用于体验控件、模态窗口、多实例、自定义绘图、多行编辑、滚动条和空间操作。

## Python Demo

Python应用直接导入`sdk/api/python`源码目录。原生扩展`engine_interface_native*.pyd`由构建项目引入`sdk/engine_interface/cmake/EngineInterfacePythonBinding.cmake`生成，使用与当前Python匹配的开发头文件和模块库。Python对象、属性和事件的用法见[Python API文档](docs/api/python.md)。

扩展须与当前Python的版本和架构匹配。将扩展及其运行资源放在独立目录后，指定该目录并启动Demo：

```cmd
python -m pip install -r sdk/api/python/requirements.txt
python -m pip install -r app/demo/python/requirements.txt
set "EASYVR_NATIVE_DIR=%RUNTIME_ROOT%\bin"
app\demo\python\run.cmd
```

上述路径假定原生扩展已部署到`%RUNTIME_ROOT%\bin`。`requirements.txt`声明Python依赖，原生扩展通过CMake构建。

## 配置

引擎读取可执行文件同目录的`config.json`。配置缺失时创建初始配置；`access_credential`缺失时生成随机字符串。

|配置项|用途|
|---|---|
|`ipc_service_port`|TCP+TLS接入端口|
|`access_credential`|接入凭据|
|`provider_list`|启动时识别并加载的layout、IME列表|
|`desktop`|Desktop程序及其启动参数|

组件的可执行文件相对路径以`config.json`所在目录为基准。默认组件如下：

|名称|角色|语言代码|可执行文件|
|---|---|---|---|
|standard_104|layout|—|`easyvr_layout.exe`|
|EasyVR English|ime|`en`|`easyvr_ime_english.exe`|
|EasyVR拼音|ime|`zh`|`easyvr_ime_chinese_pinyin.exe`|
|EasyVR日本語|ime|`ja`|`easyvr_ime_japanese.exe`|

组件显示名称来自持久配置或动态注册。源码使用`cn/en/jp`目录分类，协议使用`zh/en/ja`语言代码。

配置中的组件退出后保留条目并更新状态，可通过输入法切换对话框再次启动。运行中动态注册的组件退出后移除其条目。配置结构、远程启动参数和会话生命周期见[引擎协议](docs/engine.md)。

## VR操作

扳机用于点击控件，侧握键用于窗口空间操作。单手普通抓取支持移动和旋转；双手分别抓住窗口控制环上的两个控制块后，按选中的控制块组合约束旋转轴。激光指向带纵向滚动内容的Listbox或Textbox时，可推动对应手柄摇杆上下滚动，偏转幅度控制速度。

|快捷键|用途|
|---|---|
|`Pause`|切换实体键盘模式|
|`Alt+Shift`|切换语言，恢复该语言上次使用的IME|
|`Ctrl+Shift`|切换当前语言内的IME|
|`Ctrl+Pause`|显示或隐藏Desktop|
|`Ctrl+Alt+Pause`|重置Body跟踪中心和World偏移|
|`Tab`、`Shift+Tab`|向后、向前切换控件焦点|

Pause切换实体键盘模式。Ctrl+Pause和Ctrl+Alt+Pause在实体、虚拟模式及没有窗口时均有效。Alt+Shift和Ctrl+Shift要求实体模式及有效当前窗口。退出实体模式时清除尚未派发的输入法切换请求。

存在有效当前VR窗口且开启实体模式时，引擎接管实体键盘。输入框激活后，其下方显示“语言｜输入法名称｜输入法切换”输入条；点击切换按钮打开带“确定”“取消”的模态选择对话框。

输入界面从上到下依次为输入条、IME候选界面和虚拟键盘。每个界面相对输入区横向居中、紧贴排列，并跟随关联窗口缩放。实体模式显示输入条及IME界面；英文直通IME可以只显示输入条。

Desktop默认采用World参考对象，每次显示时定位到当前头显正前方，随后保持该世界姿态。

应用通过`run(session_name)`声明必填且非空的会话名称；使用自有循环时，在首次连接前调用`set_session_name(session_name)`，然后持续调用`pump()`。Task Manager使用该会话名显示应用，并分别显示窗口的`name`和`title`。

Desktop和File Manager通过SDK在自身所在机器读取`.easyvr`清单并启动程序。单实例由各app自身实现；layout、IME和Desktop使用单实例，Task Manager、File Manager支持多实例。引擎提供应用列表和结束应用接口，这些管理操作要求经验证的引擎本机会话。

`.easyvr`使用标准JSON：`name`保存多语言名称，`launch`保存启动方式，`icon`保存图标路径或Base64图片。名称按系统语言匹配，最终回退`en`。Desktop的`%USERPROFILE%\easyvr\desktop\config.json`只保存`.easyvr`路径；点右上角X收起Desktop，再按Ctrl+Pause显示同一个实例。字段与示例见[应用清单](docs/application_manifest.md)。

## 窗体设计器

启动`easyvr_form_designer.exe`后，从左侧工具箱拖动控件到中间设计区，右侧编辑属性和事件。启动参数中的`.easyvrui`文件由设计器打开。设计文件保存控件树、属性及事件处理函数名称；Python和C++导出分别生成设计基类及用户派生文件，已有用户文件保留。设计器内部的propertygrid基于SDK的通用grid实现，菜单使用`window.menu`及`menubar/menuitem`。

World采用SteamVR空间坐标。游戏通过手柄实现的角色移动由游戏自身维护，相关坐标需要应用提供额外接入。

## 输入法

### EasyVR拼音

基于Rime，使用万象词库和用户词典。单独按下并释放`Shift`切换拼音与英文输入模式；数字键、空格和激光可用于选词。

用户词典及动态词频保存在`%USERPROFILE%\easyvr\chinese_pinyin`。词库来源和许可说明见`app/ime/cn/easyvr_pinyin/resources/dictionary_origin.json`。

可以导入SCEL或TSV词库。关闭中文IME后，在仓库目录执行：

```cmd
python -B app/ime/cn/easyvr_pinyin/tools/import_user_dictionary.py "D:\dictionary\custom.scel" --user-directory "%USERPROFILE%\easyvr\chinese_pinyin"
```

TSV各列依次为词语、空格分隔的拼音和可选非负整数词频，以Tab分隔。导入后重新启动IME。

### EasyVR English

英文直通IME，将输入文本提交给应用，并转发应用需要处理的按键。

### EasyVR日本語

基于Rime，使用Mozc罗马字映射和社区日文方案、词典。支持罗马字输入、假名编辑、空格转换和回车提交。退格删除当前假名或尚未完成的罗马字。

|快捷键|用途|
|---|---|
|`Alt+Backquote`|在英文与记住的假名输入模式之间切换|
|`Ctrl+CapsLock`|选择平假名输入模式|
|`Alt+CapsLock`|选择片假名输入模式|
|`Shift+CapsLock`|选择英数输入模式|
|`F6`、`F7`、`F8`|将组合文本转换为平假名、全角片假名、半角片假名|
|`F9`、`F10`|将组合文本转换为全角、半角英数|

Backquote为反引号键。假名输入模式初始为平假名；选用片假名后，`Alt+Backquote`在英文与片假名之间切换，改选平假名后则在英文与平假名之间切换。

用户数据保存在`%USERPROFILE%\easyvr\japanese`。词典、方案及许可来源见`app/ime/jp/easyvr_japanese/resource_origin.json`。用户目录通过环境变量获取。

## API与协议文档

- [C++ API](docs/api/cpp.md)：公开头文件、类型、成员函数和事件。
- [Python API](docs/api/python.md)：Python对象、属性、事件及原生扩展接入。
- [引擎协议](docs/engine.md)：接入、鉴权、会话、窗口提交、绘图、输入路由和资源生命周期。
