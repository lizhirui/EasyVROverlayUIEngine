# EasyVROverlayUIEngine

EasyVROverlayUIEngine是一套用于SteamVR的公共VR界面引擎。应用通过C++或Python API创建窗口和控件，由独立的引擎进程完成VR显示、空间跟踪、控制器输入和键盘输入路由。

项目由引擎、原生接口库、语言API和独立应用组成。控件通过普通语言派生方式扩展，输入法通过独立应用接入；多个应用共用同一个引擎进程。

## 功能

- 多窗口、多实例、模态窗口，以及窗口和控件事件。
- `label`、`rich_label`、`button`、`textbox`、`combobox`、`datetime_selector`、`listbox`、`grid`、`listview`、`treeview`、`checkbox`、`radiobutton`、`numericupdown`、`slider`、`progressbar`、`panel`、`scrollpanel`、`splitter`、`image`、`screen`、`tabcontrol`、`tabpage`、`file_address_bar`、菜单、工具栏、提示和自定义绘图。
- 独立窗体设计器，使用`.easyvruifrm`设计文件，支持Python与C++代码导出。
- World、Head、Body、Left、Right五种参考对象，输入辅助界面由引擎自动定位。
- 双手激光、命中圆点、按手屏蔽冲突SteamVR动作、窗口正反面交互、侧握键六自由度移动和控制环旋转。
- 多行文本、文本选择、剪贴板、横纵滚动条和Tab焦点导航。
- 独立的虚拟键盘布局与IME进程，支持运行中切换。
- EasyVRUI拼音、EasyVRUI English和EasyVRUI日本語。
- 独立屏幕查看器`EasyVRScreen`，将Windows显示器映射为可弯曲、可缩放的VR窗口。
- 中文、英文、日文界面，默认跟随系统语言。
- 本机自动发现与远程TCP+TLS接入，支持IPv4和IPv6。

窗口采用三维位置和旋转，控件采用`left/top/width/height`逻辑坐标。`physical_scale`表示缩放倍数，1倍时每逻辑像素对应1毫米。颜色使用32位`0xRRGGBBAA`格式。

SDK窗口默认center启动定位，优先与来源窗口平行、中心对齐并沿朝向头显的法线前移；从Desktop启动其它App也可使用当前选中窗口作为跨session来源。没有有效来源时按头显居中。none保留指定的初始位姿，Engine为自动居中的窗口安排不同初始深度。

## 架构

|部分|职责|
|---|---|
|Engine|管理会话、VR表面、空间姿态、绘图执行和输入路由|
|engine_interface|在应用进程中维护窗口、控件、布局、命中、事件分发和绘图指令，提供静态库与DLL|
|API|将原生接口提供给C++和Python应用|
|App|实现Desktop、屏幕查看器、文件管理器、任务管理器、窗体设计器、Demo、虚拟键盘布局和输入法|

属性读写在SDK本地完成，绘图指令在本地批量记录并提交。引擎绘制发生变化的内容，`screen`缩放采用高质量三次插值并为普通窗口生成Overlay Mipmap链，控制器跟踪和激光随SteamVR帧同步更新。应用退出或会话断开时，引擎清理其窗口和相关资源。

输入路径按输入区状态与组件开关决定：输入区关闭或IME关闭时，实体键盘和虚拟键盘的按键直接送至当前窗口所属SDK；启用IME的输入区开启时，按键经由IME处理并提交最终文本。IME维护组合文本、候选和选词界面；引擎转发按键与提交文本，并处理输入路径切换时的事件排空。

普通窗口和容器通过`get_control_list()`管理控件，集合提供数量、名称索引、遍历和`add/insert/remove/clear`。普通控件名称采用`type_用途`，例如`label_caption`、`textbox_value`和`button_ok`；名称在构造时指定，同一集合内唯一。`tabcontrol.page_list`管理页面及标题，其存储复用公共控件集合。窗体的`menu`关联同一`control_list`中的菜单栏。事件通过`on_xxx += handler`绑定。

## 创建窗口与blank占位

应用可派生`window`并通过构造函数接收`name`。配置控件后，将其加入`control_list`。`blank`通过`name`和`rect`标记预留区域，运行时应用可通过它查询自定义内容的位置。

以下C++程序直接创建普通窗口：

```cpp
#include <easyvrui.h>
#include <memory>
#include <string>

class app_window : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::blank> blank_content;

        explicit app_window(const std::u32string &name) : easyvrui::window(name)
        {
            set_title(U"Example");
            set_rect(easyvrui::rectangle_t{0u, 0u, 960u, 640u});
            blank_content = std::make_shared<easyvrui::blank>(U"blank_content");
            blank_content->set_rect(easyvrui::rectangle_t{24u, 80u, 912u, 520u});
            get_control_list().add(blank_content);
        }
};

int main()
{
    auto window_main = std::make_shared<app_window>(U"main");
    window_main->show();
    easyvrui::run(U"sample_app");
    return 0;
}
```

Python使用同一套原生窗口与占位控件：

```python
from easyvrui import blank, rect, run, window

class app_window(window):
    def __init__(self, name):
        super().__init__(name)
        self.title = "Example"
        self.rect = rect(0, 0, 960, 640)
        self.blank_content = blank("blank_content")
        self.blank_content.rect = rect(24, 80, 912, 520)
        self.get_control_list().add(self.blank_content)

window_main = app_window("main")
window_main.show()
run("sample_app")
```

C++通过blank类型直接访问样式及交互接口受private约束；Python实例访问相应入口会抛出AttributeError。框架经普通control基类引用仍可管理该对象，其可见性和可用性的虚调用结果固定false。具体访问范围见[C++ API](docs/api/cpp.md)与[Python API](docs/api/python.md)。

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
|`app/easyvrscreen`|多显示器VR屏幕查看器|
|`app/task_manager`|应用、窗口列表、进程指标及GPU占用采样|
|`app/file_manager`|磁盘、映射网络驱动器、UNC共享、目录浏览和应用启动|
|`app/form_designer`|窗体设计、属性编辑和代码导出|
|`app/layout/standard_104`|标准104键虚拟键盘|
|`app/ime/cn/easyvrui_pinyin`|EasyVRUI拼音|
|`app/ime/en/easyvrui_english`|EasyVRUI English|
|`app/ime/jp/easyvrui_japanese`|EasyVRUI日本語|
|`docs`|引擎协议及API文档|

## 环境要求

- Windows x64、SteamVR和可用的VR头显。
- 支持Direct3D11的显卡。
- 支持C++20的MSVC工具链、Windows SDK、CMake3.24或以上版本，以及Ninja。
- 使用Python API时，需要CPython3.11或以上版本及匹配的x64原生扩展。

以仓库根目录为当前目录。构建脚本自动加载Visual Studio的x64工具链；手工执行CMake时使用x64 Native Tools命令提示符。所有构建源码依赖已随仓库提供，安装本机工具链后即可离线编译。中文、日文IME分别使用`app/ime/cn/easyvrui_pinyin/third_party`与`app/ime/jp/easyvrui_japanese/third_party`中的Rime及其依赖，构建时从各应用自带的方案和词典生成运行资源。

## 构建与部署

### 构建

在仓库根目录打开CMD。安装Visual Studio的C++桌面开发工具、Windows SDK、CMake、Ninja和64位CPython 3.11或以上版本后运行。

```cmd
build.bat --configuration Release --parallel 8
```

顶层脚本初始化一次MSVC x64环境，再依次调用各组件的`build.bat`。每个组件在自身的`build/`中配置并编译。源码和Rime构建依赖随仓库提供，构建支持离线执行。

|组件|构建结果|
|---|---|
|`sdk/engine_interface`|`build/lib`中的静态库、DLL导入库和CMake包，`build/bin`中的DLL，以及`build/include`中的公开头文件|
|`sdk/api/python`|`build/bin`中的`engine_interface_native.pyd`、`engine_interface_native.json`与Python SDK包；动态链接配置附带`engine_interface.dll`|
|`engine`|`build/bin`中的`easyvrui_engine.exe`、`easyvrui_service.exe`、`easyvrui_screen_helper.exe`和SteamVR动作资源|
|`app/desktop`、`app/form_designer`、`app/task_manager`、`app/file_manager`、`app/easyvrscreen`、`app/demo/cpp`|各自`build/bin`中的可执行文件和运行资源；`app/file_manager`同时生成`easyvrui_volume_query.exe`，`app/easyvrscreen`生成`easyvrui_screen.exe`与`easyvrscreen.easyvrui`|
|`app/layout/standard_104`、`app/ime/cn/easyvrui_pinyin`、`app/ime/en/easyvrui_english`、`app/ime/jp/easyvrui_japanese`|各自`build/bin`中的组件可执行文件。拼音和日文IME同时生成Rime预编译词库|

仓库共包含上述13个编译组件，另有脚本应用`app/demo/python`。调整单个应用时，可直接运行该应用目录的`build.bat`。Python原生扩展和C++应用使用`sdk/engine_interface/build`中的预编译SDK。单独构建这些组件前，先构建SDK并使用一致的配置。

### 安装

服务安装（默认模式，注册并启动Windows服务，设置系统环境变量`EASYVROVERLAYUIENGINE_HOME`）：

```cmd
install.bat "%ProgramFiles%\EasyVRUI"
```

便携安装（跳过Windows服务注册与系统环境变量写入，手动启动Engine）：

```cmd
install.bat "D:\Tools\EasyVRUI" --no-service
start "" "D:\Tools\EasyVRUI\bin\easyvrui_engine.exe"
```

安装时须显式指定本地磁盘上的绝对目录。默认服务模式校验受管理员保护的目标目录并通过管理员确认注册及启动`EasyVROverlayUIEngine`服务，成功后将系统环境变量`EASYVROVERLAYUIENGINE_HOME`设为规范化后的安装根目录（新启动的进程可读取该变量，写入失败时回滚安装）。`--no-service`在自定义本地目录创建便携安装，由Engine进程直接执行桌面捕获。脚本检查全部13个组件的构建配置一致，安装目录由`installation.json`标识，重装时保留既有`bin/config.json`和`app/file_manager/file_manager.json`。服务状态查询、启停与卸载命令见[引擎协议](docs/engine.md)。

|路径|内容|
|---|---|
|`bin/`|`easyvrui_engine.exe`、`easyvrui_service.exe`、`easyvrui_screen_helper.exe`、SteamVR动作资源和Engine的`config.json`|
|`app/`|各应用的可执行文件、Python脚本、`.easyvrui`清单与运行资源，包含`easyvrscreen/easyvrui_screen.exe`、`easyvrscreen/easyvrscreen.easyvrui`、`file_manager/easyvrui_volume_query.exe`及安装为`easyvrui_layout_standard_104.exe`的标准104键虚拟键盘|
|`sdk/api/cpp/include/`|C++公开头文件|
|`sdk/api/python/`|Python SDK包、原生扩展`engine_interface_native.pyd`、`engine_interface_native.json`、`requirements.txt`（默认静态链接SDK，动态链接配置同时附带`engine_interface.dll`）|
|`sdk/engine_interface/`|公开头文件、静态库、DLL导入库、CMake包与`bin/engine_interface.dll`|

首次安装建立`bin/config.json`，重装保留现有Engine配置。独立Engine首次启动时生成并保存接入凭据。服务托管的Engine读取配置中的凭据，缺省时为本次运行生成凭据。Engine以`bin/`为基准解析Desktop、layout和IME的启动路径。Desktop按应用ID合并系统清单和用户配置，系统清单位于`app/desktop/config.json`（包含C++ Demo、Python Demo、EasyVRScreen、File Manager、Form Designer、Task Manager六项），用户配置位于`%USERPROFILE%\easyvrui\desktop\config.json`。界面中的添加和移除操作更新用户配置。

Engine、SDK与内置应用把语言包编入程序和库。内置C++应用及Python原生扩展默认静态链接SDK。使用SDK DLL的第三方应用须使用与DLL一致的构建配置和动态CRT。C++应用可通过`#include <easyvrui.h>`引入公开接口。

SteamVR由用户自行启动；Engine可先于SteamVR运行并提供IPC服务，在当前Windows会话同时检测到同目录的`vrserver.exe`、`vrmonitor.exe`及其IPC管道就绪后，以`VRApplication_Background`后台方式自动连接。SteamVR异常断开或正常退出时，Engine保留服务连接和应用窗口状态，等待重新启动SteamVR后自动恢复可见窗口和激光跟踪。

## Python Demo

安装后可以从Desktop启动Python Demo，也可从仓库直接运行。后一种方式使用`sdk/api/python/build/bin`中的原生模块。运行Python应用须使用与扩展构建时相同版本和架构的CPython。

```cmd
python -B app\demo\python\main.py
```

安装时使用应用目录内的正式`.easyvrui`清单，清单中的启动入口相对于清单目录。SDK启动已安装的Python应用时，将安装目录的`sdk/api/python`加入子进程的`PYTHONPATH`。接口用法见[Python API参考](docs/api/python.md)。

## 配置

引擎读取可执行文件同目录的`config.json`。配置缺失时创建初始配置；`access_credential`缺失时生成随机字符串。

|配置项|用途|
|---|---|
|`ipc_service_port`|TCP+TLS接入端口|
|`access_credential`|接入凭据|
|`provider_list`|启动时识别并加载的layout、IME列表|
|`desktop`|Desktop程序及其启动参数|

组件的可执行文件相对路径以`config.json`所在目录为基准。默认组件如下：

|名称|角色|语言代码|安装后可执行文件（构建名）|
|---|---|---|---|
|standard_104|layout|—|`easyvrui_layout_standard_104.exe`（构建名`easyvrui_layout.exe`）|
|EasyVRUI English|ime|`en`|`easyvrui_ime_english.exe`|
|EasyVRUI拼音|ime|`zh`|`easyvrui_ime_chinese_pinyin.exe`|
|EasyVRUI日本語|ime|`ja`|`easyvrui_ime_japanese.exe`|

组件显示名称来自持久配置或动态注册。源码使用`cn/en/jp`目录分类，协议使用`zh/en/ja`语言代码。拼音和日本語的候选区与翻页文案分别固定为中文和日文。English采用英文直通，输入文字直接提交，界面可只显示输入条。

配置中的组件退出后保留条目并更新状态，可通过输入法切换对话框再次启动。运行中动态注册的组件退出后移除其条目。配置结构、远程启动参数和会话生命周期见[引擎协议](docs/engine.md)。

## VR操作

扳机用于点击控件，侧握键用于窗口空间操作。单手普通抓取支持移动和旋转；双手分别抓住窗口控制环上的两个控制块后，按选中的控制块组合约束旋转轴。激光命中或捕获窗口时按左右手分别提升SteamVR交互动作优先级以屏蔽冲突动作，最近可见窗面遮挡同手激光，有效交点处显示命中圆点。SDK同时提供窗口级全局手柄按键事件`window.on_global_pointer_down`与`window.on_global_pointer_up`。激光指向带纵向滚动内容的Listbox或Textbox时，可推动对应手柄摇杆上下滚动，偏转幅度控制速度。

|快捷键|用途|
|---|---|
|`Pause`|切换实体键盘模式|
|`Alt+Shift`|切换语言，恢复该语言上次使用的IME|
|`Ctrl+Shift`|切换当前语言内的IME|
|`Ctrl+Pause`|显示或隐藏Desktop|
|`Ctrl+Alt+Pause`|重置Body跟踪中心和World偏移，在新的World原点显示红色十字|
|`Tab`、`Shift+Tab`|向后、向前切换控件焦点|
|`PrintScreen`|实体模式且有当前窗口时，将当前VR视角复制到剪贴板|
|`Alt+PrintScreen`|实体模式且有当前窗口时，将当前选中窗口的平面纹理图像复制到剪贴板|

两种截图均以PNG和Windows位图格式写入剪贴板；写入成功后，在视野中央显示约2秒的头显相对、输入穿透提示浮窗。普通`PrintScreen`在捕获前收起上一次提示并等待隐藏帧，首次读取SteamVR镜像遇到全黑帧时短暂重试。

World重置成功后，红色十字在新的坐标原点显示15秒，再次重置会刷新显示时间。对比同一个应用的启动位置时，可观察红十字与窗口的相对位置。`startup_position = none`用指定的World相对位姿启动。`center`按来源窗口或头显摆放。

Pause切换实体键盘模式。Ctrl+Pause和Ctrl+Alt+Pause在实体、虚拟模式及没有窗口时均有效。Alt+Shift和Ctrl+Shift要求实体模式及有效当前窗口。退出实体模式时清除尚未派发的输入法切换请求。

按住`Alt`时菜单显示助记符下划线，单独按下再松开`Alt`可进入或退出菜单键盘导航。`Alt+Shift`切换输入语言时保持编辑控件焦点。

存在有效当前VR窗口且开启实体模式时，引擎接管实体键盘。输入框激活且启用IME时，显示“语言｜输入法名称｜输入法切换”输入条；点击切换按钮打开带“确定”“取消”的模态选择对话框。

虚拟键盘模式下，输入条、IME候选界面和虚拟键盘从上到下依次在输入区下方横向居中、紧贴排列，并跟随关联窗口缩放。实体键盘模式下，输入条右上角贴合当前窗口右下角，IME候选界面在输入区下方横向居中；英文直通IME可只显示输入条。

## 内置应用

Desktop、File Manager、Task Manager、Form Designer、EasyVRScreen及C++、Python Demo在界面操作失败时通过错误对话框（`messagebox` / `show_messagebox`）反馈。

### Desktop与屏幕查看器（EasyVRScreen）

Desktop默认采用World参考对象，每次显示时定位到当前头显正前方，随后保持该世界姿态。

EasyVRScreen（`easyvrui_screen.exe` / `easyvrscreen.easyvrui`）可从Desktop或应用清单启动，按Windows显示器拓扑为每个显示器创建独立VR窗口并在热插拔时自动同步。底部工具栏提供指针输入、实体键盘转发、虚拟键盘、IME输入开关，支持重置/锁定定位及实时显示捕获FPS与渲染FPS（帧率口径见[引擎协议](docs/engine.md)）。用户配置保存在`%LOCALAPPDATA%\easyvrui\easyvrscreen\config.json`。

### Task Manager与File Manager

Task Manager展示各会话名称、窗口`name`/`title`、进程指标以及独立的GPU标签页。GPU标签页在选中并可见时采样本机显卡，支持适配器切换、按PID或程序分组、列排序及专用/共享显存、引擎利用率和复制通道统计；结束指定进程前要求确认。应用列表中的会话指标与GPU标签页的本机进程采样分别统计。

应用通过`run(application_name)`声明必填且非空的会话名称；使用自有循环时，在首次连接前调用`set_application_name(application_name)`，然后持续调用`pump()`。

File Manager支持本地磁盘、映射网络驱动器（显示UNC目标）、`\\server`网络共享枚举与目录浏览，后台维护容量为4的卷信息查询工作进程池（`easyvrui_volume_query.exe`）避免阻塞主界面，并支持直接启动`.easyvrui`清单或通过`file_manager.json`中的`association_map`关联打开文件。

Desktop和File Manager通过SDK的`launch_application()`在自身所在机器读取`.easyvrui`清单并启动程序。清单以`type`标识应用类型，省略时为`application`。单实例由应用自身实现。layout、IME、Desktop和EasyVRScreen使用单实例，Task Manager和File Manager支持多实例。引擎提供应用列表和结束应用接口，这些管理操作要求经验证的引擎本机会话。

C++应用通过`easyvrui/application_management.h`调用应用清单、启动和会话管理接口。Python应用可从`easyvrui.application_management`导入对应接口。

`.easyvrui`使用标准JSON：`name`保存多语言名称，`launch`保存启动方式，`icon`保存图标路径或Base64图片。名称按系统语言匹配，最终回退`en`。Desktop的`%USERPROFILE%\easyvrui\desktop\config.json`只保存`.easyvrui`路径；点右上角X收起Desktop，再按Ctrl+Pause显示同一个实例。字段与示例见[应用清单](docs/application_manifest.md)。

World采用SteamVR空间坐标。游戏通过手柄实现的角色移动由游戏自身维护，相关坐标需要应用提供额外接入。

## 窗体设计器

启动`easyvrui_form_designer.exe`后，使用新建或打开进入设计工作区。启动参数中的`.easyvruifrm`文件由设计器直接打开。左侧工具箱可拖入控件，中间显示设计区，右侧编辑属性。设计文件保存控件树、属性、集合配置及图片数据。控件栏按注册顺序排列，属性栏按名称排列，属性定义沿控件继承关系递归组合。在画布上点击`tabcontrol`页签可独立切换当前设计视图以放置和编辑该页内控件，窗体运行时的默认选中页通过`selected_index`属性配置。设计器同时监测已打开文件的磁盘变化：检测到外部修改时弹出重载确认（本地有未保存改动时单独提示），拒绝重载后继续编辑并在保存时遇到外部更新会再次弹出覆盖确认。

从工具箱拖入日期时间选择器`datetime_selector`后，点击属性面板的`datetime`值打开内嵌同一原生`datetime_selector`控件的编辑对话框。使用日历和时间按钮调整，或用Clear清空。点击编辑窗口底部的确定应用到画布。设计文件的`datetime`类型使用`YYYY-MM-DD HH:MM:SS`字符串或`null`，导出C++和Python窗体时保留该初始值。

运行预览后，属性栏只读显示大纲中主选控件的运行时属性。每个文档各自保有运行窗口和锁定快照。点击属性栏顶部的锁按钮冻结属性，解锁后立即恢复实时显示。带差异的属性行可用右侧应用按钮写回设计文档，可撤销或重做。结构体可按整行或按单个字段应用。停止预览后，属性栏恢复设计期编辑。

导出菜单以窗体名为基名并统一附加`_ui`后缀：Python导出为同目录的`*_ui.py`（如`main_form_ui.py`与类`main_form_ui`），C++导出为同目录的`*_ui.h`与`*_ui.cpp`（如`main_form_ui.h`、`main_form_ui.cpp`与类`main_form_ui`）。应用将生成的源文件编入工程并派生该布局类，通过`on_xxx += handler`添加事件处理。启动预览前确认保存，启动后可用同一按钮停止。

生成的布局类将全部非root控件公开为与control.name完全相同的成员：C++引用为public，Python使用同名实例属性。名称在整份设计中唯一，并符合C++/Python标识符规则且避开root SDK公开入口。生成类仅提供构造函数（C++声明在`*_ui.h`、实现在`*_ui.cpp`）；默认name参数直接使用设计rootname字面量。Python文件使用import easyvrui，在`__init__`中逐控件、逐属性直接构造值记录并组装集合；绘图资源共用SDK的`drawing_image`加载接口。

窗体名称由设计文件名确定，在属性栏只读；通过移动文件选择新的位置或名称，设计器同步窗体名称并记忆最近目录。设计器内部的propertygrid基于SDK的通用grid实现。

## 输入法

### EasyVRUI拼音

基于Rime，使用雾凇拼音中文词库、用户词典和Octagram万象LTS简体文法模型。词库预编译和文法模型组装在本地构建期间完成。单独按下并释放`Shift`切换拼音与英文输入模式。数字键、空格和激光可用于选词。

用户词典及动态词频保存在`%USERPROFILE%\easyvrui\chinese_pinyin`。拼写支持简拼和常见韵母错序，按实际拼音匹配候选。词库、插件和模型的版本及许可见`app/ime/cn/easyvrui_pinyin/resources/resource_origin.json`。

可以导入SCEL或TSV词库。关闭中文IME并确认已构建中文IME后，在仓库目录执行（安装版可通过`--ime`指定已安装的`easyvrui_ime_chinese_pinyin.exe`）：

```cmd
python -B app/ime/cn/easyvrui_pinyin/tools/import_user_dictionary.py "D:\dictionary\custom.scel" --user-directory "%USERPROFILE%\easyvrui\chinese_pinyin"
```

TSV各列依次为词语、空格分隔的拼音和可选非负整数词频，以Tab分隔。导入后重新启动IME。

### EasyVRUI English

英文直通IME，将输入文本提交给应用，并转发应用需要处理的按键。

### EasyVRUI日本語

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

用户数据保存在`%USERPROFILE%\easyvrui\japanese`。词典、方案及许可来源见`app/ime/jp/easyvrui_japanese/resource_origin.json`。用户目录通过环境变量获取。

## API与协议文档

- [C++ API](docs/api/cpp.md)：公开头文件、类型、成员函数和事件。
- [Python API](docs/api/python.md)：Python对象、属性、事件及原生扩展接入。
- [引擎协议](docs/engine.md)：接入、鉴权、会话、窗口提交、绘图、输入路由和资源生命周期。
