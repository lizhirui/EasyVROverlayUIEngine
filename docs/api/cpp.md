# C++API接口参考

本文对应`repo/sdk/api/cpp/include`中的公开头文件，介绍声明、参数、返回值、事件与调用约束。头文件路径以该公开包含目录为基准；例如`easyvr/control/window.h`可写成`#include "easyvr/control/window.h"`。

## 图标工具栏与悬停提示

`easyvr/control/toolbar.h`、`easyvr/control/toolbutton.h`和`easyvr/control/tooltip.h`声明三个通用组件，也可通过`easyvr/easyvr.h`包含。三个构造函数都只接收`const u32string &name`。

|类型|接口与用途|
|---|---|
|`toolbar : container_control`|通过继承的`get_control_list()`维护子控件，按集合顺序横排|
|`toolbutton : button`|整个按钮区域响应点击；仅绘制图标，说明通过悬停提示显示|
|`tooltip : text_control`|独立提示组件，可关联button、label、textbox等普通control|

`toolbar::get_tool_size()/set_tool_size(size_t)`读写正方形工具格边长，默认40，必须大于0。`get_spacing()/set_spacing(double)`读写间距，默认6.0，必须为有限非负数；布局向上取整为像素。可见子控件连续排列，隐藏项不占位置。工具格在栏内垂直居中；空间不足的完整工具格从绘制、命中和Tab焦点候选中排除。工具栏尺寸由继承的`set_rect()`设置，子控件的实际矩形由工具栏管理。

`toolbutton::get_icon_source()`返回`const shared_ptr<const drawing_image> &`，`set_icon_source(shared_ptr<const drawing_image>)`保存图像引用，空指针清除图标，引用变化触发`on_icon_source_changed`。图像保持宽高比，居中绘制在按钮内侧6像素的区域。`get_tooltip_text()/set_tooltip_text(const u32string &)`读写说明，空字符串关闭提示。按钮继承`on_click`、`enabled`、`tab_index`、悬停和焦点行为；禁用状态降低图标不透明度。文字说明使用`tooltip_text`，按钮的显示内容为图标。

`tooltip::set_target(control *)`关联目标，`nullptr`清除关联；`get_target()`返回当前有效目标，目标销毁或dispose后返回空指针。关联目标须属于同一运行时。`get_text()/set_text(const u32string &)`读写说明，字体与前景、背景颜色通过继承的text_control/control接口设置。将tooltip加入目标所属窗口或该窗口中的容器，即可在窗口overlay阶段显示。组件默认矩形为零，不增加指针命中区域或Tab焦点。

提示在目标悬停时出现，离开、隐藏、禁用或解除关联后消失。提示按字素边界换行，保持原字号，位置约束在窗口内容区域；高度不足时末行显示省略号。`toolbutton`自动使用同一提示绘制逻辑，应用直接设置`tooltip_text`即可。

`toolbar`的`tool_size/spacing`、`toolbutton`的`tooltip_text`及`tooltip`的`text`参与属性容器读写，变化通过继承的`on_property_changed`通知。图像资源和目标关联使用各自setter设置。

`control::get_input_rectangle() const`返回控件本地坐标的输入区域`rectangle_t`；默认覆盖整个控件，派生编辑控件可覆写为当前编辑区域。`combobox::open_dropdown()`、`close_dropdown()`和`get_is_dropdown_open() const`用于展开、收起和查询下拉列表。

## 菜单与可编辑表格

### 菜单头文件与继承

|头文件|类型与用途|
|---|---|
|`easyvr/control/menu_container.h`|`menu_container : container_control`，菜单集合的共同基类|
|`easyvr/control/menuitem_collection.h`|`menuitem_collection`，维护菜单项次序、名称索引和所有权|
|`easyvr/control/menuitem.h`|`menuitem : menu_container`，菜单项及其子菜单|
|`easyvr/control/menubar.h`|`menubar : menu_container`，窗口菜单栏和弹出菜单|
|`easyvr/control/grid.h`|`grid : selection_control`，二维数据、编辑、选择和滚动|
|`easyvr/control/listview.h`|`listview : grid`，带图标和稳定行ID的列表视图|

`window::get_menu()/set_menu(shared_ptr<menubar>)`读写窗口固有菜单，空指针表示空菜单，变化触发`on_menu_changed`。菜单占据标题栏下方区域，`get_content_top()`包含菜单高度。`menubar(name)`和`menuitem(name)`仅要求不可变的名称。

`menu_container`公开`item_list`、`get_menubar()`、`on_item_added`和`on_item_removed`，并实现容器的子项查询、插入、删除及渲染接口。`menuitem::get_submenu()`返回同一子菜单集合。

|集合方法|用途|
|---|---|
|`get_size()`、`is_empty()`|查询数量和空状态|
|`contains(item/name)`、`get_index(item)`|成员检查及次序查询|
|`get_item(index/name)`、`operator[](index/name)`|按索引或名称取得菜单项|
|`get_item_list()`|只读菜单项指针序列|
|`add(item)`、`insert(index, item)`|添加或插入引用、shared_ptr形式的菜单项；名称在集合内唯一|
|`remove(index/item/name)`、`clear()`|移除或清空；remove返回所持有的shared_ptr|

`menuitem`的`text`、`shortcut`、`checkable`、`checked`、`separator`分别使用同名`get_*/set_*`访问，`icon`通过`get_icon()/set_icon(shared_ptr<const drawing_image>)`设置。上述属性分别触发`on_text_changed`、`on_shortcut_changed`、`on_checkable_changed`、`on_checked_changed`、`on_separator_changed`和`on_icon_changed`。展开及关闭通知为`on_opening/on_closed`，执行菜单项使用继承的`on_click`。

`menubar`的`font`和`row_height`使用`get_*/set_*`访问，分别触发`on_font_changed/on_row_height_changed`。`open()`进入菜单模式，`close(restore_focus = true)`关闭菜单并按参数恢复焦点；`get_is_open()`与`get_is_submenu_open(item)`查询展开状态。`invoke_item(item)`执行菜单项，`hover_item(item)`更新指向项，`handle_key(key, shift, ctrl, alt, meta)`处理键盘并返回是否消费；四个修饰参数默认false。`get_item_rectangle(item)`、`get_popup_rectangle(item)`、`get_item_at(left, top)`和`contains_point(left, top)`用于布局与命中，`notify_structure_changed()`刷新结构。菜单整体使用`on_opening/on_closed`通知。

### grid数据类型

|类型|字段或取值|
|---|---|
|`grid_value_t`|`variant<u32string, int64_t, double, bool>`|
|`grid_column_t`|`text`、`width = 160u`、`editable = true`|
|`grid_cell_t`|从0开始的`row/column`及相等比较|
|`grid_selection_mode_t`|`cell`或`row`|
|`grid_cell_render_t`|`cell/rectangle/value/selected/hovered/editing`，提供给单元格绘制回调|

`grid(name)`只要求名称。下列读写属性使用同名`get_*/set_*`：`column_list`、`row_count`、`selection_mode`、`multi_select`、`selected_index`、`scroll_offset`、`horizontal_scroll_offset`、`row_height`、`header_height`、`read_only`和`edit_text`。

|方法|用途|
|---|---|
|`get_cell_value(row, column)`、`set_cell_value(row, column, value)`|读取或更新单元格|
|`set_data_provider(row_count, reader, writer = {})`|使用外部数据；reader返回grid_value_t，writer接收行列、值和错误字符串引用并返回bool|
|`refresh_data()`|外部数据更新后刷新显示|
|`set_cell_renderer(renderer)`|自定义可见单元格绘制，参数为render_context和grid_cell_render_t|
|`set_edit_validator(validator)`|提交前校验，接收单元格、值和错误字符串引用并返回bool|
|`get_value_text(value)`|静态方法，将值转换为显示文本|
|`get_cell_at(left, top)`、`get_cell_rectangle(row, column)`|局部坐标命中及单元格矩形|
|`select_cell(row, column, extend = false, toggle = false)`、`clear_selection()`|更新选择|
|`get_selected_cell_list()`、`get_cell_selected(row, column)`|查询选择|
|`get_visible_row_count()`、`get_maximum_scroll_offset()`、`get_maximum_horizontal_scroll_offset()`|查询可视范围和滚动上限|
|`get_vertical_scrollbar_visible()`、`get_horizontal_scrollbar_visible()`|查询滚动条可见性|
|`set_column_width(column, value)`|调整列宽|
|`begin_scrollbar_drag(left, top)`、`update_scrollbar_drag(left, top)`、`end_scrollbar_drag()`|滚动条拖动|
|`begin_edit(row, column)`、`commit_edit()`、`commit_edit(value)`、`cancel_edit()`|开始、提交或取消编辑；begin/commit返回bool|
|`get_editing()`、`get_edit_cell()`、`get_edit_error()`|查询编辑状态、可选单元格和错误文本|
|`get_editor()`|访问当前文本编辑器|
|`get_property_container()`、`set_property_container()`|通用属性容器读写|

事件为`on_column_list_changed`、`on_column_width_changed`、`on_column_click`、`on_selection_changed`、`on_cell_double_click`、`on_cell_value_changed`、`on_scroll_offset_changed`、`on_horizontal_scroll_offset_changed`、`on_row_height_changed`、`on_header_height_changed`、`on_edit_started`、`on_edit_committed`、`on_edit_cancelled`和`on_edit_failed`，均采用`event_container<event_data_t &>`。

派生grid可覆盖`read_cell_value`、`write_cell_value`、`get_cell_value_choice_list`、`get_row_icon`和`render_cell`，分别实现数据读取、写入、可选值、图标和绘制。单击可编辑单元格即可开始编辑，可选值由grid显示选择菜单。IME定位使用当前编辑单元格的可见矩形。Form Designer的propertygrid由container_control组合grid、textbox和combobox。listview复用grid的滚动、选择和绘制基础，并提供自己的`listview_column_t/listview_row_t`及`get_row_list()/set_row_list()`、`on_row_list_changed/on_row_double_click`。

## 使用约定

### 命名空间与链接

窗口、控件、事件、几何和应用接口位于`easyvr`命名空间。`drawing_image`、`drawing_path`、`drawing_buffer`、`text_engine`及`engine_interface_*`接口位于全局命名空间。`get_preferred_ui_language()`也是全局函数；同一环境头文件中的其他函数位于`easyvr`。

API头文件与预编译的`engine_interface`库组合使用。静态库调用方定义`ENGINE_INTERFACE_STATIC`；DLL调用方使用导入声明，并与DLL使用兼容的动态CRT。C++接口包含标准库字符串、容器和回调，调用程序应使用兼容的编译器、标准库、编译配置和ABI。具体应用负责关联头文件与静态库或动态库。

声明中的`ENGINE_INTERFACE_API`是导出标记，以下签名省略该标记。头文件中为方便使用而引入的`using std::...`按标准库原义理解。

### 类型、单位与返回值

|约定|含义|
|---|---|
|`u32string`、`std::u32string`、`U"..."`|Unicode码点序列，用于控件名、界面文字和字体名称|
|`string`、`std::string`|在本API明确表示文本时通常为UTF-8；协议键、诊断和Base64另按对应接口解释|
|`uint32_t color`|按`0xRRGGBBAA`排列；Alpha=0完全透明，Alpha=255不透明|
|`rectangle_t`|无符号整数逻辑坐标，字段顺序为left、top、width、height|
|`render_rectangle_t`|double逻辑坐标，允许绘图使用浮点位置|
|`window.position`|相对于参考目标的偏移，单位米|
|`window.rotation`与欧拉角接口|XYZ旋转，单位度；组合顺序为Rz×Ry×Rx|
|`physical_scale`|逻辑像素物理尺寸的缩放倍数；1倍时每逻辑像素对应1毫米|
|`index`、`start`|通常从0开始，具体参见对应接口|
|文本选择位置|UTF-32码点偏移；实际选择、移动和删除会对齐字素边界|
|`optional<T>`|有值时提供T，无值时为`nullopt`|
|对象指针|可能为`nullptr`的情况在接口说明中列出|
|`const T &`|借用只读引用，其有效期依赖原对象及后续修改|
|`void`|通过对象状态、事件或完成回调交付效果|

`std::u32string`中的一个元素是一个码点。一个可见字素可能由多个码点组成；文本选区的长度依然以码点计数。

### 线程、生命周期与事件

控件在创建时归属于当前UI线程。窗口、容器、文本和消息循环操作应在所属线程执行；后台工作完成后，通过`control_base::begin_invoke(callback)`投递更新。事件回调由UI消息分派调用，等待模态结果或同步请求时也可能发生回调重入。

控件构造只要求`name`。名称必须非空且不含U+0000，文字应由有效Unicode标量组成；名称构造后只读；同一个控件容器中的名称唯一，不同容器可以使用相同名称。容器允许按名称取得对象。对象只能有一个父级，父子结构和窗口参考链均不得成环。

`add(control &)`等引用重载由调用方保证对象存活；`add(shared_ptr<control>)`等重载由容器保留共享所有权。`remove`和`clear`表示移出容器，`dispose`表示释放对象。`hide`保留窗口供再次显示，`close`走关闭及模态完成流程。

常见控件事件类型为`event_container<event_data_t &>`，回调签名是`void(control_base &source, event_data_t &event)`。使用`add`可取得取消订阅的token；使用`+=`可直接注册。

```cpp
#include "easyvr/easyvr.h"
#include <memory>

int main()
{
    auto window_main = std::make_shared<easyvr::window>(U"main");
    auto button_ok = std::make_shared<easyvr::button>(U"ok");
    button_ok->set_rect(easyvr::rectangle_t{24u, 80u, 200u, 44u});
    button_ok->set_text(U"确定");
    button_ok->on_click += [](easyvr::control_base &source, easyvr::event_data_t &event)
    {
        source.invalidate();
    };

    window_main->get_control_list().add(button_ok);
    window_main->show();
    easyvr::run(U"demo");
}
```

### 继承关系与属性读写

```text
control_base
└── control
    ├── text_control
    │   ├── label
    │   ├── button
    │   ├── textbox
    │   └── selection_control
    │       ├── item_control
    │       │   ├── combobox
    │       │   └── listbox
    │       ├── grid
    │       │   └── listview
    │       └── treeview
    └── container_control
        ├── panel
        │   └── tabpage
        ├── tabcontrol
        └── window
```

派生类继承其祖先全部public成员；后文每个类型列出自身声明的成员及重载，继承的同名方法按C++覆盖与名称隐藏规则使用。`text_control`提供文字前景色与字体；普通`control`和容器提供背景色。窗口标题、页签标题各有独立文字外观属性。

属性常规调用使用`get_xxx()`与`set_xxx(value)`。整体读取可使用`get_property_container(result)`，局部批量赋值使用`set_property_container(value,error_list)`。批量赋值只处理已注册且可写的键；未匹配键及只读项不产生赋值。值类型严格匹配对应属性，建议显式构造`uint64_t`、`uint32_t`等类型。批量调用保留已成功的修改，后续失败不会回滚。

Tab导航针对当前窗口内可聚焦、可见、启用并处于活动页面的控件。正数tab_index先按数值升序排列；0排在其后。同组按窗口绝对top升序、再按left升序排列，位置相同保留遍历顺序。Tab向前、Shift+Tab向后，首尾循环。Pause切换实体键盘拦截模式；文本焦点控制IME/layout的显示，其他可聚焦控件仍可接收按键。

激活编辑控件后，输入区下方的辅助输入条显示语言、IME名称和“输入法切换”按钮。点击按钮后先排空并收起输入界面，再打开模态对话框；layout独立选择，语言列表决定IME列表的过滤范围。各语言暂选在点击“确定”后应用，取消时丢弃；关闭后返回原编辑控件。实体键盘模式且存在有效当前窗口时，Alt+Shift切换语言并恢复该语言上次使用的IME，Ctrl+Shift切换当前语言内的IME。

### 事件数据

|事件组|常见data字段|
|---|---|
|属性变化|`property:u32string`、`old:property_value`、`new:property_value`|
|激光指针|`pointer`和`hand`、窗口坐标`left/top`、控件局部坐标`x/y`、`captured`；字段按事件上下文提供|
|按键|`key`、`shift`、`ctrl`、`alt`、`meta`|
|手柄状态|`hand`、`trigger`、`grip`、`joystick_x`、`joystick_y`、`joystick_pressed`、`primary`、`secondary`|
|控件容器|`control:uint64_t`、`index:uint64_t`|
|页面添加或移除|`page:uint64_t`、`index:uint64_t`；添加时另有`text`|
|页签文字修改|`page`、`old`、`new`|
|文本选区|`start:uint64_t`、`length:uint64_t`|
|项目或页签选择|`selected:int64_t`|
|交互结束|`cancelled:bool`|
|关闭前|`cancel:bool`，置为true请求取消正常关闭|
|可消费输入|`handled:bool`，置为true表示已处理，具体事件决定默认行为是否继续|

事件附加字段使用`property_container`，读取前可调用`contains`。向已存在字段写新值需先`remove`再`insert`。摇杆值为0至255的整数；primary对应左手X/右手A，secondary对应左手Y/右手B。trigger和grip以true表示按下，false表示释放。

### 远程连接启动参数

连接入口读取当前进程启动参数，所有远程选项使用`--name=value`形式：

|参数|用途与默认值|
|---|---|
|`--easyvr-host=地址`|远程主机名、IPv4或裸IPv6地址，例如`::1`；使用远程模式时必填|
|`--easyvr-port=端口`|十进制端口，默认49537，有效范围1至65535|
|`--easyvr-access-credential=凭据`|远程接入凭据，必填|
|`--easyvr-public-key-fingerprint=指纹`|服务公钥SHA-256十六进制指纹，必填|

应用自己的启动参数可以直接同时提供。本地程序使用自动发现；普通控件创建和`run(session_name)`入口使用当前连接。低层`connection`也遵循同一连接配置。协议消息定义见`repo/docs/engine.md`。

## 公开头文件索引

|模块|头文件|
|---|---|
|应用入口|`easyvr/easyvr.h`、`easyvr/application.h`、`easyvr/engine_configuration.h`|
|基础值与空间几何|`easyvr/common/value.h`、`easyvr/common/color.h`、`easyvr/geometry/vec3.h`、`easyvr/geometry/quat.h`、`easyvr/geometry/pose.h`、`easyvr/control/reference_object.h`|
|事件与属性|`easyvr/event/event_signal.h`、`easyvr/event/event_container.h`、`easyvr/control/property.h`、`easyvr/control/property_change_guard.h`|
|控件基类与容器|`easyvr/control/control_base.h`、`easyvr/control/control.h`、`easyvr/control/text_control.h`、`easyvr/control/container_control.h`、`easyvr/control/control_collection.h`、`easyvr/control/panel.h`|
|文字与项目控件|`easyvr/control/label.h`、`easyvr/control/button.h`、`easyvr/control/textbox.h`、`easyvr/control/text_editor.h`、`easyvr/control/item_control.h`、`easyvr/control/item_collection.h`、`easyvr/control/combobox.h`、`easyvr/control/listbox.h`|
|页签与窗口|`easyvr/control/tabpage.h`、`easyvr/control/tabpage_collection.h`、`easyvr/control/tabcontrol.h`、`easyvr/control/window.h`、`easyvr/client/dialog_future.h`|
|自定义绘图|`easyvr/render/render_context.h`、`drawing_image.h`、`drawing_path.h`、`drawing_buffer.h`、`easyvr/render/command_renderer.h`、`easyvr/render/render_style.h`|
|输入组件|`easyvr/input/input_provider.h`|
|连接与运行时集成|`easyvr/client/connection.h`、`easyvr/core/ui_runtime.h`|
|文字与环境工具|`easyvr/common/text_encoding.h`、`easyvr/common/grapheme_map.h`、`easyvr/common/u32string_hash.h`、`easyvr/common/optional_type.h`、`driver/text/text_engine.h`、`driver/process/application_environment.h`|
|错误与语言|`easyvr/common/error_diagnostic.h`、`easyvr/common/error.h`、`easyvr/localization/error.h`、`easyvr/localization/request_error.h`、`easyvr/localization/language_pack.h`|
|编码与协议配套|`easyvr/common/drawing_validation.h`、`easyvr/serialization/property_encode.h`、`easyvr/serialization/error_encode.h`、`easyvr/serialization/protocol_key.h`|
|特殊按键解析|`easyvr/common/keyboard_key.h`|
|C调用约定与链接宏|`engine_interface.h`、`engine_interface_api.h`|

## 应用入口

### `easyvr/easyvr.h`

常用控件、应用、事件和绘图接口的聚合入口。普通窗口应用通常从此头文件开始。

聚合头直接提供application、request_error、控件基类与全部具体控件、容器、render_context、connection、input_provider、drawing_image和drawing_path。engine_configuration、绘图记录器及其他工具按下文各自头文件包含。

### `easyvr/application.h`

窗口应用消息循环及输入界面显示入口。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`void show_input_ui(window &item, const rectangle_t &rectangle, std::function<void(const json &)> completion = {})`|为item窗口的逻辑输入区rectangle唤起IME/layout；completion接收操作响应。|
|`void hide_input_ui(std::function<void(const json &)> completion = {})`|收起当前输入区及关联IME/layout；completion在操作响应后执行。|
|`void run(const std::u32string &session_name)`|以session_name注册会话后运行应用事件循环；名称必填且不得为空。窗口应用在没有可运行窗口或停止后返回，输入组件使用其组件运行入口。|
|`void set_session_name(const std::u32string &session_name)`|设置建立连接前使用的会话名称；名称不得为空，连接已建立后只能提供与已注册名称一致的值。|
|`void pump()`|分派当前可用的消息和回调；application版本同时更新并提交需要刷新的窗口。|

### `easyvr/engine_configuration.h`

引擎激光偏移、Body中心和输入组件选择接口。

#### `engine_configuration`

声明：`class engine_configuration`。

get_current()提供配置入口，默认构造函数也公开。偏移getter/setter作用于当前服务配置；select_input_provider通过异步完成回调交付结果。Body中心也可由全局Ctrl+Alt+Pause重置，系统报告为Ctrl+Alt+Break时作用相同。Ctrl+Pause唤出引擎配置中的Desktop应用，Pause切换实体键盘模式。

|声明|用途与调用语义|
|---|---|
|`engine_configuration() = default`|构造对象；参数、默认状态和约束见本类型说明。|
|`static engine_configuration &get_current()`|返回配置入口的库管理引用。|
|`vec3_t get_laser_position_offset() const`|读取激光起点的三维偏移，默认全0。|
|`void set_laser_position_offset(const vec3_t &value)`|设置激光起点的三维偏移，默认全0。|
|`vec3_t get_laser_rotation_offset() const`|读取激光三轴角度偏移，默认全0。|
|`void set_laser_rotation_offset(const vec3_t &value)`|设置激光三轴角度偏移，默认全0。|
|`bool reset_body_center()`|按当前头部姿态重置Body参考中心，返回操作结果。|
|`std::vector<provider_info_t> get_input_provider_list() const`|查询引擎已登记的输入组件及其运行和选择状态。|
|`bool start_input_provider(uint64_t id)`|尝试启动指定id的已配置输入组件，返回操作结果。|
|`void select_input_provider(uint64_t id, std::function<void(const json &)> completion = {}, bool default_provider = false)`|选择指定id的输入组件；completion接收选择响应。|

### `easyvr/application_catalog.h`

`application_entry_t.name`保存匹配后的名称，`icon_path`保存图标路径，`icon_data`保存内嵌图片的原始文件字节。`language`为空时匹配系统语言并回退`en`。清单字段见[应用清单](../application_manifest.md)。

应用清单读取、本机启动、应用快照查询与结束入口。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`application_entry_t read_application_entry(const std::filesystem::path &manifest_path, const std::u32string &language = {})`|读取`.easyvr`清单并解析为启动描述，清单缺失或字段非法时抛出异常。|
|`uint32_t launch_application(const std::filesystem::path &manifest_path, const std::vector<std::u32string> &extra_argument_list = {})`|在调用进程所在机器上读取清单并启动该应用，返回新进程PID；extra_argument_list追加到清单声明的参数之后。Python条目通过解释器环境变量与模块参数启动。启动失败抛出异常。|
|`std::vector<application_snapshot_t> get_application_snapshot_list()`|查询引擎返回的本机已验证应用快照列表，含会话名称与窗口列表。|
|`bool terminate_application(uint64_t session_id)`|结束目标会话对应的进程，返回引擎给出的操作结果。|
|`bool close_application_window(uint64_t session_id, uint64_t window_id)`|请求目标会话正常关闭指定窗口，返回事件是否送达。|

清单解析与启动都在SDK本地完成，因此程序与引擎可以位于不同机器。单实例由应用自身实现。清单中的`single_instance`作为描述信息读取，实例协调由目标app执行。应用列表与结束操作要求经验证的引擎本机会话；列表包含Desktop，过滤输入组件。Desktop和输入组件受结束操作保护。

## 基础值与空间几何

### `easyvr/common/value.h`

字体、控件矩形、JSON类型别名及基本值检查。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`using json = nlohmann::json`|nlohmann::json类型别名，承载JSON值。|
|`string encode_json(const json &value)`|将JSON值编码为UTF-8文本，并使用项目约定的括号换行形式。|
|`double read_number(const json &value, const string &field)`|从value读取有限数值；field作为诊断字段名。|
|`void validate_name(const u32string &name)`|检查控件名非空且不包含U+0000。|

#### `font_t`

声明：`struct font_t`。

纯数据字体值，family为系统字体名称，size为uint64_t逻辑字号且必须大于0；默认Segoe UI、18、bold=false、italic=false。operator==逐字段比较。

|声明|用途与调用语义|
|---|---|
|`static constexpr uint64_t DEFAULT_SIZE = uint64_t{18u}`|font_t默认逻辑字号。|
|`u32string family = U"Segoe UI"`|系统字体家族名称。|
|`uint64_t size = DEFAULT_SIZE`|字体逻辑字号或缓冲字节数，具体语义见所属类型。|
|`bool bold = false`|是否加粗。|
|`bool italic = false`|是否斜体。|
|`bool operator==(const font_t &other) const = default`|按对应成员值比较是否相等，返回bool。|

#### `rectangle_t`

声明：`struct rectangle_t`。

纯数据控件矩形，所有字段为uint64_t。声明默认值为left=0、top=60、width=160、height=40；控件setter要求宽高均为正。operator==逐字段比较。

|声明|用途与调用语义|
|---|---|
|`uint64_t left = 0u`|矩形左边或命中点的横坐标。|
|`uint64_t top = 60u`|矩形上边或命中点的纵坐标。|
|`uint64_t width = 160u`|矩形宽度或图像像素宽度。|
|`uint64_t height = 40u`|矩形高度或图像像素高度。|
|`bool operator==(const rectangle_t &other) const = default`|按对应成员值比较是否相等，返回bool。|

### `easyvr/common/color.h`

RRGGBBAA颜色值及分量、十六进制和透明度操作。

#### `color_t`

声明：`struct color_t`。

默认value=0，即完全透明黑色；32位排列为RRGGBBAA，最低8位为透明度，0完全透明、255不透明。

|声明|用途与调用语义|
|---|---|
|`uint32_t value = 0u`|32位RRGGBBAA颜色值。|
|`color_t() = default`|构造本类型实例；参数含义见本类型说明及签名。|
|`explicit color_t(uint32_t value)`|构造本类型实例；参数含义见本类型说明及签名。|
|`std::array<uint8_t, 4u> get_rgba() const`|按R、G、B、A顺序返回4个8位分量。|
|`std::string get_hex() const`|返回0x开头的RRGGBBAA十六进制颜色字符串。|
|`color_t create_with_alpha(uint8_t alpha) const`|保留RGB并替换alpha，返回新的颜色值。|
|`bool operator==(const color_t &other) const = default`|按对应成员值比较是否相等，返回bool。|

### `easyvr/geometry/vec3.h`

三维向量。

#### `vec3_t`

声明：`struct vec3_t`。

默认零向量。operator==逐分量进行按double精度缩放的近似比较，非有限值比较返回false。

|声明|用途与调用语义|
|---|---|
|`double x = 0.0`|向量或四元数的X分量。|
|`double y = 0.0`|向量或四元数的Y分量。|
|`double z = 0.0`|向量或四元数的Z分量。|
|`static bool is_equal(double left, double right)`|以double精度阈值和数值尺度比较有限浮点数；非有限值返回false。|
|`bool operator==(const vec3_t &other) const`|按三个double分量进行近似比较，使用is_equal规则。|
|`vec3_t operator+(vec3_t b) const`|逐分量相加，返回新vec3_t。|
|`vec3_t operator-(vec3_t b) const`|逐分量相减，返回新vec3_t。|
|`vec3_t operator*(double scalar) const`|所有分量乘以scalar，返回新向量。|
|`double calculate_dot_product(vec3_t b) const`|返回与b的点积。|
|`vec3_t calculate_cross_product(vec3_t b) const`|返回与b的叉积。|
|`double get_length() const`|返回三维向量长度。|
|`vec3_t get_normalized() const`|返回单位长度向量或单位四元数；零值、过小值和非有限输入抛出异常。|

### `easyvr/geometry/quat.h`

四元数旋转。

#### `quat_t`

声明：`struct quat_t`。

默认单位旋转{x=0,y=0,z=0,w=1}。轴角和欧拉角接口使用度；create_from_euler组合为Rz×Ry×Rx。get_inverse/rotate以规范化旋转解释当前值。

|声明|用途与调用语义|
|---|---|
|`double x = 0.0`|向量或四元数的X分量。|
|`double y = 0.0`|向量或四元数的Y分量。|
|`double z = 0.0`|向量或四元数的Z分量。|
|`double w = 1.0`|四元数的实部分量；单位旋转为1。|
|`quat_t operator*(quat_t b) const`|组合当前四元数与b，b对应旋转首先作用。|
|`quat_t get_normalized() const`|返回单位长度向量或单位四元数；零值、过小值和非有限输入抛出异常。|
|`quat_t get_inverse() const`|返回逆旋转或逆位姿。|
|`vec3_t rotate(vec3_t v) const`|用当前四元数旋转向量v，返回旋转结果。|
|`static quat_t get_axis(vec3_t v, double angle)`|按单位轴v和angle度创建轴角四元数；调用方提供单位轴。|
|`static quat_t create_from_euler(vec3_t v)`|按XYZ角度创建旋转，组合为Rz×Ry×Rx。|
|`vec3_t get_euler_angle_vector() const`|返回与当前四元数等价的XYZ欧拉角，单位度；不同角度组合可能表示同一姿态。|
|`static quat_t create_from_axis_basis(vec3_t a, vec3_t b, vec3_t c)`|按三个轴基向量a/b/c创建并归一化旋转。|
|`static quat_t blend(quat_t a, quat_t b, double t)`|对a/b进行最短同向的归一化线性插值，t通常取0至1。|

### `easyvr/geometry/pose.h`

位置与四元数旋转的组合位姿。

#### `pose_t`

声明：`struct pose_t`。

默认position为零、rotation为单位四元数。a*b表示将b的局部位姿组合到a中；transform_point执行旋转再平移。

|声明|用途与调用语义|
|---|---|
|`vec3_t position`|三维平移。|
|`quat_t rotation`|四元数旋转；pointer_state_t表示手柄当前旋转。|
|`pose_t operator*(const pose_t &b) const`|组合当前位姿与b，b首先作用，再由当前位姿变换。|
|`pose_t get_inverse() const`|返回逆旋转或逆位姿。|
|`vec3_t transform_point(vec3_t v) const`|将局部点v变换到当前位姿的父参考系。|

### `easyvr/control/reference_object.h`

窗口参考目标及名称转换。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`u32string get_reference_object_type_name(reference_object_type_t value)`|把参考目标枚举转换为Unicode名称。|
|`reference_object_type_t parse_reference_object_type(const u32string &value)`|把Unicode名称解析为参考目标；无效名称抛出异常。|

#### `reference_object_type_t`

声明：`enum class reference_object_type_t`。

|枚举项|含义|
|---|---|
|`world`|世界空间参考。|
|`body`|跟随身体位置并保持已校准朝向的参考，可通过reset_body_center重新校准。|
|`head`|头显参考，跟随位置和旋转。|
|`left`|左手柄参考。|
|`right`|右手柄参考。|
|`window`|另一窗口参考，通过reference_object_t.window指定。|
|`input_ui`|输入界面参考，供独立输入组件辅助窗口使用。|

#### `reference_object_t`

声明：`struct reference_object_t`。

|声明|用途与调用语义|
|---|---|
|`reference_object_type_t type = reference_object_type_t::world`|参考目标类别。|
|`uint64_t window = 0u`|type为window时引用的窗口编号；其他类型通常保持0。|
|`bool is_window() const`|判断reference_object是否引用另一窗口。|
|`bool operator==(const reference_object_t &other) const`|按对应成员值比较是否相等，返回bool。|

## 事件与属性

### `easyvr/event/event_signal.h`

按注册顺序调用的泛型事件链。

#### `event_signal<source_type, argument_type_list...>`

声明：`class event_signal`。

模板参数为source_type和argument_type_list...，处理函数签名为void(source_type &, argument_type_list &...)。add返回注册token；remove和operator-=使用token，operator+=返回事件链引用。call按注册顺序调用；当前调用使用处理函数列表快照，本轮增删在下一次调用体现。回调异常向调用方传播。事件链由所属对象线程使用。

|声明|用途与调用语义|
|---|---|
|`uint64_t add(std::function<void(source_type &, argument_type_list &...)> callback)`|注册非空回调并返回uint64_t token，供后续remove或operator-=使用。|
|`event_signal &operator+=(std::function<void(source_type &, argument_type_list &...)> callback)`|注册callback并返回事件链引用，适合C#式追加语法；需要撤销时优先调用add保留token。|
|`bool remove(uint64_t token)`|删除token指定的处理函数；找到返回true，否则false。|
|`event_signal &operator-=(uint64_t token)`|移除token对应处理函数，并返回事件链引用。|
|`void clear()`|移除全部处理函数。|
|`bool is_empty() const`|判断容器或事件链是否为空。|
|`void call(source_type &source, argument_type_list &...argument_list) const`|按注册顺序，以source和引用参数调用当前事件链；回调返回void。|

### `easyvr/event/event_container.h`

以control_base为事件源的事件链类型别名。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`using event_container = event_signal<control_base, argument_type_list...>`|template<typename... argument_type_list>的别名，事件源固定为control_base。|

### `easyvr/control/property.h`

属性值、属性容器及属性表访问模板。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`using property_error_list_t = vector<exception_ptr>`|异常指针列表；传入set_property_container以收集赋值错误。|
|`using property_value = variant<monostate, u32string, uint32_t, uint64_t, int32_t, int64_t, double, bool, vector<uint32_t>, vector<uint64_t>, vector<int32_t>, vector<int64_t>, vector<double>, vector<u32string>, list<uint32_t>, list<u32string>, font_t, rectangle_t, vec3_t, reference_object_t, tab_position_t, std::set<reference_object_type_t>, grid_selection_mode_t, startup_position_t>`|属性支持的值类型全集，字段实际类型严格匹配，monostate表示空值。|


三个属性访问模板供派生控件注册与读写属性。它们属于公开配套函数：

|声明|用途|
|---|---|
|`template<typename callback_type> void set_property_value(property_error_list_t *error_list, callback_type callback)`|执行callback；error_list为空时传播异常，否则把异常加入列表|
|`template<typename object_type, typename getter_type> void get_registered_property(const object_type &object, property_container &result, u32string_view name, getter_type getter)`|调用getter并写入result；optional无值时保存monostate|
|`template<typename object_type, typename getter_type, typename setter_type> void set_registered_property(object_type &object, const property_container &value_list, u32string_view name, getter_type getter, setter_type setter)`|当setter可用且键存在时按getter对应值类型读取属性，再调用setter|

#### `property_container`

声明：`class property_container`。

可用property_container{}创建空容器。属性键使用UTF-32，值使用property_value。insert只插入新键，重复键抛出duplicate_property；先remove再insert可更新值。get_value查询缺失键时抛出unknown_property，get_property<T>按实际variant类型严格读取，类型不匹配抛出property_type_mismatch。它不进行隐式数字类型转换。

|声明|用途与调用语义|
|---|---|
|`bool contains(u32string_view key) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`bool is_empty() const`|判断容器或事件链是否为空。|
|`size_t get_size() const`|返回集合项数。|
|`const property_value &get_value(u32string_view key) const`|按key返回属性variant只读引用；缺失键抛出unknown_property。|
|`void insert(u32string key, property_value value)`|插入新属性。键重复时抛出duplicate_property，模板重载把value转换为property_value；数值类型须与预期setter一致。|
|`const unordered_map<u32string, property_value, u32string_hash, equal_to<>> &get_item_list() const`|返回属性哈希表的const引用，迭代顺序不固定。|
|`bool remove(u32string_view key)`|移除key对应的属性；存在返回true，不存在返回false。|
|`template <typename item_type> const item_type &get_property(u32string_view key) const`|按key返回item_type只读引用；缺失键或类型不一致时抛出异常。|
|`template <typename item_type> void insert(u32string key, item_type value)`|插入新属性。键重复时抛出duplicate_property，模板重载把value转换为property_value；数值类型须与预期setter一致。|

### `easyvr/control/property_change_guard.h`

属性修改作用域。

#### `property_change_guard`

声明：`class property_change_guard`。

从构造到析构形成一次属性修改作用域；通常使用auto change = item.get_change_guard()。析构签名为noexcept(false)，正常结束时可能传播变化处理异常；它合并变化通知，不提供状态回滚。对象不可复制。

|声明|用途与调用语义|
|---|---|
|`explicit property_change_guard(control_base &owner)`|构造对象；参数、默认状态和约束见本类型说明。|
|`~property_change_guard() noexcept(false)`|结束属性修改作用域并完成变化处理，可能传播异常。|
|`property_change_guard(const property_change_guard &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`property_change_guard &operator=(const property_change_guard &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|

## 控件基类与容器

### `easyvr/control/control_base.h`

控件标识、父级、生命周期、属性访问和基础事件。

#### `event_data_t`

声明：`struct event_data_t`。

|声明|用途与调用语义|
|---|---|
|`control_base &source`|事件源控件引用，其生命周期由所属对象管理。|
|`property_container data`|事件附加属性容器；具体字段取决于事件类型。|
|`u32string name`|事件名称；部分直接调用的事件链可保留空名称。|

#### `control_base`

声明：`class control_base : public std::enable_shared_from_this<control_base>`。

身份与生命周期基类，继承std::enable_shared_from_this<control_base>。构造函数为protected，供派生类调用。name和type在构造后只读；get_id()为运行时编号。控件不可复制。对象操作遵循所属UI线程约束，跨线程更新使用begin_invoke。继承的shared_from_this()和weak_from_this()遵循标准库共享所有权规则；引用方式管理的控件通常使用容器及控件接口访问。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_disposed`|对象释放时触发。|
|`event_container<event_data_t &> on_property_changed`|某个可读属性值变化时触发，data含property、old和new。|
|`event_container<event_data_t &> on_controller_input`|手柄按键或摇杆状态变化时触发；data含hand、trigger、grip、joystick_x、joystick_y、joystick_pressed、primary和secondary。|
|`virtual ~control_base()`|析构对象，结束其资源或引用的生命周期。|
|`uint64_t get_id() const`|读取运行时分配的对象编号。|
|`control_base *get_parent() const`|读取父对象指针，顶层对象为nullptr。|
|`bool get_disposed() const`|读取对象是否已释放。|
|`virtual text_editor *get_editor()`|返回可用文本编辑器指针；基类默认nullptr。|
|`virtual const text_editor *get_editor() const`|返回可用文本编辑器指针；基类默认nullptr。|
|`void invalidate()`|请求重绘所属窗口；适用于自定义状态改变后刷新画面。|
|`void dispose()`|释放控件及关联运行时资源；释放后停止使用该对象。|
|`void begin_invoke(std::function<void()> callback)`|将callback排入对象所属UI线程；对象在执行前释放时跳过回调。|
|`void attach_parent(control_base &owner)`|绑定父对象。要求相同运行时、双方存活、当前无父级且不形成环；容器添加通常会自动调用。|
|`void detach_parent()`|解除父级关系；容器移除通常会自动调用。|
|`virtual void process_input(event_data_t &event)`|处理控件输入事件的虚函数；可派生扩展，event携带源对象和事件数据。|
|`property_change_guard get_change_guard()`|返回属性修改作用域；用局部变量保持它存活，退出作用域时完成属性变化通知。|
|`const u32string &get_name() const`|读取构造时确定的名称。|
|`const u32string &get_type() const`|读取对象类型名称。|
|`virtual void get_property_container(property_container &result) const`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`virtual void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr)`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`control_base(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|
|`ui_runtime &get_runtime() const`|取得所属运行时引用，供派生控件扩展使用。|
|`bool get_has_runtime() const noexcept`|判断所属运行时是否仍存活，供派生类在析构清理前检查。|
|`void initialize_text_editor(text_editor &editor)`|为组合的text_editor安装所属运行时的文字测量与命中接口。|
|`virtual void process_property_change(event_data_t &event)`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|
|`virtual void process_change_completed(const property_container &previous, const property_container &current)`|在一轮属性变化完成后对previous/current属性快照执行派生处理。|
|`virtual bool get_is_visual_property(const u32string &key) const`|判断指定属性是否影响绘图，供派生类区分空间更新和内容更新。|

### `easyvr/control/control.h`

可视控件公共属性和输入事件。

#### `control`

声明：`class control : public control_base`。

可直接构造的可视基类。默认rect为{0,60,160,40}，visible=true、enabled=true、tab_index=0；默认不接受焦点。背景色默认0x162738FF。容器内坐标使用相对父级的逻辑单位。

继承`control_base`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_background_color_changed`|背景色，格式0xRRGGBBAA改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_visible_changed`|可见状态改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_enabled_changed`|可交互状态改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_index_changed`|Tab焦点顺序，默认0改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_moved`|逻辑位置或窗口空间位置改变时触发；以源对象的当前属性为准。|
|`event_container<event_data_t &> on_size_changed`|rect宽高改变时触发。|
|`event_container<event_data_t &> on_pointer_enter`|激光进入控件时触发。|
|`event_container<event_data_t &> on_pointer_leave`|激光离开控件时触发。|
|`event_container<event_data_t &> on_pointer_move`|激光在控件上的指向变化时触发。|
|`event_container<event_data_t &> on_pointer_down`|激光扳机按下时触发。|
|`event_container<event_data_t &> on_pointer_up`|激光扳机释放或捕获取消时触发，cancelled表示是否取消。|
|`event_container<event_data_t &> on_click`|完成控件点击或默认激活时触发。|
|`event_container<event_data_t &> on_scroll`|滚动输入到达控件时触发。|
|`event_container<event_data_t &> on_focus_in`|控件获得键盘焦点时触发。|
|`event_container<event_data_t &> on_focus_out`|控件失去键盘焦点时触发。|
|`event_container<event_data_t &> on_key_down`|按键按下时触发；data含key和修饰键状态。|
|`event_container<event_data_t &> on_key_up`|按键释放时触发。|
|`explicit control(const u32string &name)`|构造对象；参数、默认状态和约束见本类型说明。|
|`virtual bool is_focusable() const`|查询控件类型是否可接收焦点；实际焦点还受visible、enabled和窗口模态状态影响。|
|`const rectangle_t &get_rect() const`|读取相对父级的逻辑矩形。|
|`void set_rect(const rectangle_t &value)`|设置相对父级的逻辑矩形。|
|`uint32_t get_background_color() const`|读取背景色，格式0xRRGGBBAA。|
|`void set_background_color(uint32_t value)`|设置背景色，格式0xRRGGBBAA。|
|`bool get_visible() const`|读取可见状态。|
|`virtual void set_visible(bool value)`|设置可见状态。|
|`bool get_enabled() const`|读取可交互状态。|
|`void set_enabled(bool value)`|设置可交互状态。|
|`uint64_t get_tab_index() const`|读取Tab焦点顺序，默认0。|
|`void set_tab_index(uint64_t value)`|设置Tab焦点顺序，默认0。|
|`virtual double get_content_top() const`|读取正文起始的逻辑top偏移。|
|`virtual void render(render_context &context) const`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`virtual void render_overlay(render_context &context) const`|绘制控件浮层，例如组合框弹出菜单。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`~control() override`|析构对象，结束其资源或引用的生命周期。|
|`void show()`|显示控件或窗口，并触发对应的可见性与窗口生命周期行为。|
|`void hide()`|隐藏控件或窗口。相关焦点、捕获和输入区按窗口状态释放。|
|`void focus()`|请求将键盘焦点移到本控件。|
|`void activate()`|激活本对象所属窗口；窗口重载激活自身。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`rectangle_t rect`|派生类可访问的相对父级的逻辑矩形；常规赋值使用setter以产生变化通知。|
|`uint32_t background_color = render_style::CONTROL_BACKGROUND_COLOR`|派生类可访问的背景色，格式0xRRGGBBAA；常规赋值使用setter以产生变化通知。|
|`bool visible = true`|派生类可访问的可见状态；常规赋值使用setter以产生变化通知。|
|`bool enabled = true`|派生类可访问的可交互状态；常规赋值使用setter以产生变化通知。|
|`uint64_t tab_index = 0u`|派生类可访问的Tab焦点顺序，默认0；常规赋值使用setter以产生变化通知。|
|`control(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

### `easyvr/control/text_control.h`

带文字控件的字体与前景色。

#### `text_control`

声明：`class text_control : public control`。

字体与前景色基类，构造函数为protected。默认前景色0xD1DEF0FF，字体为Segoe UI、18、普通字重和非斜体。文字内容由具体控件定义。

继承`control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_foreground_color_changed`|文字前景色，格式0xRRGGBBAA改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_font_changed`|文字字体改变时触发，属性变化事件通常含property、old和new。|
|`uint32_t get_foreground_color() const`|读取文字前景色，格式0xRRGGBBAA。|
|`void set_foreground_color(uint32_t value)`|设置文字前景色，格式0xRRGGBBAA。|
|`const font_t &get_font() const`|读取文字字体。|
|`void set_font(const font_t &value)`|设置文字字体。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`uint32_t foreground_color = render_style::TEXT_FOREGROUND_COLOR`|派生类可访问的文字前景色，格式0xRRGGBBAA；常规赋值使用setter以产生变化通知。|
|`font_t font`|派生类可访问的文字字体；常规赋值使用setter以产生变化通知。|
|`text_control(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

### `easyvr/control/container_control.h`

可容纳子控件的基类及统一容器访问接口。

#### `container_control`

声明：`class container_control : public control`。

容器基类，构造函数为protected。get_control_list()提供普通子控件容器；get_child_*等虚函数提供统一容器视图。tabcontrol重载该视图，使其操作页面集合。普通容器的子项没有标题，insert_child的text应为空。

继承`control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_control_added`|添加子控件时触发，data含control和index。|
|`event_container<event_data_t &> on_control_removed`|移除子控件时触发，data含control和index。|
|`control_collection &get_control_list()`|返回直接子控件容器引用，可按名称索引并执行add/insert/remove/clear。|
|`const control_collection &get_control_list() const`|返回直接子控件容器引用，可按名称索引并执行add/insert/remove/clear。|
|`virtual vector<control *> get_child_list() const`|返回本容器的直接子控件指针列表。|
|`virtual vector<control *> get_active_child_list() const`|返回参与当前页面交互与显示的子控件列表。|
|`virtual bool contains_child(const control &child) const`|判断给定子控件或名称是否属于本容器。|
|`virtual bool contains_child(const u32string &child_name) const`|判断给定子控件或名称是否属于本容器。|
|`virtual size_t get_child_count() const`|返回直接子控件数量。|
|`virtual control &get_child(size_t index) const`|按0起始位置或名称取得子控件引用。|
|`virtual control &get_child(const u32string &child_name) const`|按0起始位置或名称取得子控件引用。|
|`virtual size_t get_child_index(const control &child) const`|取得指定子控件的0起始位置；不属于容器时抛出异常。|
|`virtual void insert_child(size_t index, control &child, const u32string &text)`|在index处插入子控件并提供集合文字。普通容器使用空text；页签容器将text作为页签标题。超出末尾时追加。|
|`virtual void insert_child(size_t index, std::shared_ptr<control> child, const u32string &text)`|在index处插入子控件并提供集合文字。普通容器使用空text；页签容器将text作为页签标题。超出末尾时追加。|
|`virtual std::shared_ptr<control> remove_child(control &child)`|移除并返回子控件。引用添加的对象仍由调用方负责生命周期。|
|`virtual void clear_child_list()`|移除全部子控件。|
|`virtual void set_child_text(control &child, const u32string &text)`|设置子对象在集合中的显示文字；主要供tabcontrol的页签标题使用。|
|`virtual const u32string &get_child_collection_name() const`|返回本容器子集合的属性名称。|
|`virtual const u32string &get_child_reference_name() const`|返回子对象在集合事件中的引用字段名称。|
|`virtual optional<u32string> get_child_text(const control &child) const`|返回子对象的集合显示文字；普通控件容器为nullopt。|
|`virtual optional<u32string> get_selected_child_property_name() const`|返回选中子项的属性名；容器没有选择概念时为nullopt。|
|`virtual optional<int64_t> get_collection_selected_index() const`|返回集合选中索引；普通容器为nullopt。|
|`virtual control *get_selected_child() const`|返回选中的子控件指针；没有选中项时为nullptr。|
|`virtual bool is_child_active(const control &child) const`|判断子控件是否位于当前活动页面。|
|`virtual optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const`|返回容器为child安排的逻辑矩形；无需托管布局时为nullopt。|
|`virtual optional<int64_t> get_selection_index_at(double left, double top, const rectangle_t &rectangle) const`|查询给定逻辑坐标对应的可选子项索引；未命中时为nullopt。|
|`void add(control &child)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`void add(std::shared_ptr<control> child)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`void insert(size_t index, control &child)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void insert(size_t index, std::shared_ptr<control> child)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void remove(control &child)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`void clear()`|清空当前容器或记录器。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`container_control(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|

### `easyvr/control/control_collection.h`

有序、按名称索引的控件容器。

#### `control_collection`

声明：`class control_collection`。

持有有序子控件，名称在当前容器内唯一。index从0开始；insert越过末尾时追加。按name查询为平均O(1)，按位置取得元素为O(1)，中间插入和移除需移动有序项。引用重载不接管对象销毁，调用方保证对象比容器中的引用活得更久；shared_ptr重载保留共享所有权。remove解除父关系并返回对象；引用添加时返回值可能不拥有对象。共享指针为空、重名、已有父级或形成环都会失败。

|声明|用途与调用语义|
|---|---|
|`explicit control_collection(container_control &owner)`|构造本类型实例；参数含义见本类型说明及签名。|
|`~control_collection()`|析构对象，结束其资源或引用的生命周期。|
|`size_t get_size() const`|返回集合项数。|
|`bool is_empty() const`|判断容器或事件链是否为空。|
|`bool contains(const control &item) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`bool contains(const u32string &name) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`control &get_control(size_t index) const`|按index或name返回控件引用；不存在时抛出异常。|
|`control &get_control(const u32string &name) const`|按index或name返回控件引用；不存在时抛出异常。|
|`size_t get_index(const control &item) const`|返回对象或文字在集合中的0起始位置；不存在时抛出异常。|
|`const vector<control *> &get_item_list() const`|返回当前集合的只读有序列表；该引用的有效性随所属容器生命周期和后续修改变化。|
|`void insert(size_t index, control &item)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void insert(size_t index, std::shared_ptr<control> item)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void add(control &item)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`void add(std::shared_ptr<control> item)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`std::shared_ptr<control> remove(size_t index)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`std::shared_ptr<control> remove(control &item)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`std::shared_ptr<control> remove(const u32string &name)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`void clear()`|清空当前容器或记录器。|
|`control &operator[](size_t index) const`|按0起始位置或名称取得对象引用，行为与get_control/get_page一致。|
|`control &operator[](const u32string &name) const`|按0起始位置或名称取得对象引用，行为与get_control/get_page一致。|

### `easyvr/control/panel.h`

普通子控件面板。

#### `panel`

声明：`class panel : public container_control`。

普通内容面板，只增加名称构造方式，继承container_control全部公共接口。

继承`container_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`explicit panel(const u32string &name)`|构造对象；参数、默认状态和约束见本类型说明。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`panel(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|

## 文字与项目控件

### `easyvr/control/label.h`

静态文本标签。

#### `label`

声明：`class label : public text_control`。

静态标签，默认text为空；继承text_control。标签不接受键盘焦点，默认绘制不显示交互悬停强调。

继承`text_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_text_changed`|文本内容改变时触发，属性变化事件通常含property、old和new。|
|`explicit label(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`const u32string &get_text() const`|读取文本内容。|
|`void set_text(const u32string &value)`|设置文本内容。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

### `easyvr/control/button.h`

可聚焦和点击的文本按钮。

#### `button`

声明：`class button : public text_control`。

文本按钮，默认text为空，支持焦点和on_click；继承text_control。

继承`text_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_text_changed`|文本内容改变时触发，属性变化事件通常含property、old和new。|
|`explicit button(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`bool is_focusable() const override`|查询控件类型是否可接收焦点；实际焦点还受visible、enabled和窗口模态状态影响。|
|`const u32string &get_text() const`|读取文本内容。|
|`void set_text(const u32string &value)`|设置文本内容。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

### `easyvr/control/textbox.h`

文本输入、选区、多行与滚动条控件。

#### `textbox`

声明：`class textbox : public text_control`。

文本输入控件，默认text与charset为空，read_only=false，max_length=0，multiline=false，两条滚动条显示开关均为false，选区起点和长度均为0。multiline保留换行；单行模式移除换行。修改max_length或charset会规范现有文本。字号和布局决定实际行高，文本索引以码点计数并对齐字素边界。

继承`text_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_text_changed`|文本内容改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_read_only_changed`|用户输入只读状态；程序仍可设置文本改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_selection_changed`|选择状态变化时触发；文本编辑器使用start/length，项目与页签使用selected。|
|`event_container<event_data_t &> on_max_length_changed`|文本最大码点数，0表示不限；截断保留完整字素改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_charset_changed`|允许输入的码点集合；空字符串允许全部合法字符改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_multiline_changed`|多行模式，默认false改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_horizontal_scrollbar_visible_changed`|横向滚动条显示开关改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_vertical_scrollbar_visible_changed`|纵向滚动条显示状态改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> &on_text_input`|已接收文本输入时触发。|
|`event_container<event_data_t &> &on_composition_changed`|编辑器本地组合状态变化时触发，data含text、candidate_list和candidate_index。|
|`explicit textbox(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`text_editor *get_editor() override`|读取文本编辑器指针；无编辑器或当前不可编辑时为nullptr。|
|`const text_editor *get_editor() const override`|读取文本编辑器指针；无编辑器或当前不可编辑时为nullptr。|
|`bool is_focusable() const override`|查询控件类型是否可接收焦点；实际焦点还受visible、enabled和窗口模态状态影响。|
|`const u32string &get_text() const`|读取文本内容。|
|`void set_text(const u32string &value)`|设置文本内容。|
|`bool get_read_only() const`|读取用户输入只读状态；程序仍可设置文本。|
|`void set_read_only(bool value)`|设置用户输入只读状态；程序仍可设置文本。|
|`bool get_multiline() const`|读取多行模式，默认false。|
|`void set_multiline(bool value)`|设置多行模式，默认false。|
|`bool get_horizontal_scrollbar_visible() const`|读取横向滚动条显示开关。|
|`void set_horizontal_scrollbar_visible(bool value)`|设置横向滚动条显示开关。|
|`bool get_vertical_scrollbar_visible() const`|读取纵向滚动条显示状态。|
|`void set_vertical_scrollbar_visible(bool value)`|设置纵向滚动条显示状态。|
|`uint64_t get_selection_start() const`|读取选区较小端的码点位置。|
|`uint64_t get_selection_length() const`|读取选区包含的码点数。|
|`uint64_t get_selection_anchor() const`|读取选区锚点，保留选择方向。|
|`uint64_t get_selection_active() const`|读取选区活动端，即当前插入端。|
|`void set_selection(uint64_t anchor, uint64_t active)`|以anchor和active指定带方向的选择范围；位置限制在文本范围并对齐字素边界。|
|`void set_selection_start(uint64_t value)`|设置选区较小端的码点位置。|
|`void set_selection_length(uint64_t value)`|设置选区包含的码点数。|
|`u32string get_selected_text() const`|读取选区文本副本。|
|`void replace_selected_text(const u32string &value)`|以value替换当前选区；作为程序修改入口，可用于read_only控件。|
|`uint64_t get_max_length() const`|读取文本最大码点数，0表示不限；截断保留完整字素。|
|`void set_max_length(uint64_t value)`|设置文本最大码点数，0表示不限；截断保留完整字素。|
|`const u32string &get_charset() const`|读取允许输入的码点集合；空字符串允许全部合法字符。|
|`void set_charset(const u32string &value)`|设置允许输入的码点集合；空字符串允许全部合法字符。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void render_overlay(render_context &context) const override`|绘制控件浮层，例如组合框弹出菜单。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`void select(uint64_t start, uint64_t length = 0u)`|选择从start起的length个码点；默认length为0，即放置插入点。|
|`void replace_selection(const u32string &text)`|按用户编辑方式替换当前选区；read_only为true时保持原文本。|
|`const u32string &get_composition() const`|返回编辑器本地暂存的组合文本。|
|`void set_composition(const u32string &text, const std::vector<u32string> &candidate_list = {}, uint64_t candidate_index = 0u)`|设置本地组合文本、候选列表和候选索引；触发组合变化。用于自定义编辑显示，普通IME提交使用input_provider::commit_text。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|
|`void process_change_completed(const property_container &previous, const property_container &current) override`|在一轮属性变化完成后对previous/current属性快照执行派生处理。|

### `easyvr/control/text_editor.h`

供文本输入控件组合使用的编辑接口。

#### `text_editor`

声明：`class text_editor`。

编辑行为配套类，可供自定义text_control组合使用。构造时提供owner、文字读取回调、文字写入回调以及尾部预留宽度。默认只读关闭、多行关闭、两条滚动条关闭、max_length=0、无字符集限制、无选区和组合文本。它本身不是control树中的可视控件。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_text_input`|已接收文本输入时触发。|
|`event_container<event_data_t &> on_selection_changed`|选择状态变化时触发；文本编辑器使用start/length，项目与页签使用selected。|
|`event_container<event_data_t &> on_composition_changed`|编辑器本地组合状态变化时触发，data含text、candidate_list和candidate_index。|
|`text_editor(text_control &owner, std::function<const u32string &()> text_getter, std::function<void(const u32string &)> text_setter, double trailing_width = 0.0)`|构造对象；参数、默认状态和约束见本类型说明。|
|`text_editor(const text_editor &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`text_editor &operator=(const text_editor &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`text_control &get_owner() const`|读取所属对象。|
|`const u32string &get_text() const`|读取文本内容。|
|`void set_text(const u32string &value)`|设置文本内容。|
|`bool get_read_only() const`|读取用户输入只读状态；程序仍可设置文本。|
|`void set_read_only(bool value)`|设置用户输入只读状态；程序仍可设置文本。|
|`uint64_t get_max_length() const`|读取文本最大码点数，0表示不限；截断保留完整字素。|
|`void set_max_length(uint64_t value)`|设置文本最大码点数，0表示不限；截断保留完整字素。|
|`const u32string &get_charset() const`|读取允许输入的码点集合；空字符串允许全部合法字符。|
|`void set_charset(const u32string &value)`|设置允许输入的码点集合；空字符串允许全部合法字符。|
|`uint64_t get_selection_start() const`|读取选区较小端的码点位置。|
|`uint64_t get_selection_length() const`|读取选区包含的码点数。|
|`uint64_t get_selection_anchor() const`|读取选区锚点，保留选择方向。|
|`uint64_t get_selection_active() const`|读取选区活动端，即当前插入端。|
|`void set_selection(uint64_t anchor, uint64_t active)`|以anchor和active指定带方向的选择范围；位置限制在文本范围并对齐字素边界。|
|`void set_selection_start(uint64_t value)`|设置选区较小端的码点位置。|
|`void set_selection_length(uint64_t value)`|设置选区包含的码点数。|
|`u32string get_selected_text() const`|读取选区文本副本。|
|`void select(uint64_t start, uint64_t length = 0u)`|选择从start起的length个码点；默认length为0，即放置插入点。|
|`void replace_selected_text(const u32string &value)`|以value替换当前选区；作为程序修改入口，可用于read_only控件。|
|`void replace_selection(const u32string &value)`|按用户编辑方式替换当前选区；read_only为true时保持原文本。|
|`const u32string &get_composition() const`|返回编辑器本地暂存的组合文本。|
|`void set_composition(const u32string &value, const std::vector<u32string> &value_list = {}, uint64_t index = 0u)`|设置本地组合文本、候选列表和候选索引；触发组合变化。用于自定义编辑显示，普通IME提交使用input_provider::commit_text。|
|`const std::vector<u32string> &get_candidate_list() const`|读取编辑器暂存的候选文字列表。|
|`uint64_t get_candidate_index() const`|读取编辑器当前候选索引。|
|`void set_candidate_index(uint64_t value)`|设置编辑器当前候选索引。|
|`double get_trailing_width() const`|读取文本区尾部预留宽度。|
|`double get_line_height() const`|读取当前字体对应的逻辑行高。|
|`bool get_multiline() const`|读取多行模式，默认false。|
|`void set_multiline(bool value)`|设置多行模式，默认false。|
|`bool get_horizontal_scrollbar_visible() const`|读取横向滚动条显示开关。|
|`void set_horizontal_scrollbar_visible(bool value)`|设置横向滚动条显示开关。|
|`bool get_vertical_scrollbar_visible() const`|读取纵向滚动条显示状态。|
|`void set_vertical_scrollbar_visible(bool value)`|设置纵向滚动条显示状态。|
|`void set_measure_handler(std::function<double(const u32string &, const font_t &)> handler)`|设置文本宽度测量回调，参数为Unicode文本和font_t，返回逻辑宽度。|
|`void set_hit_test_handler(std::function<uint64_t(const u32string &, const font_t &, double)> handler)`|设置文字横坐标命中回调，返回UTF-32码点位置。|
|`double get_scroll_x() const`|读取横向滚动偏移，逻辑单位。|
|`double get_scroll_y() const`|读取纵向滚动偏移，逻辑单位。|
|`double get_maximum_scroll_x() const`|读取可用的最大横向滚动偏移。|
|`double get_maximum_scroll_y() const`|读取可用的最大纵向滚动偏移。|
|`void scroll_by(double x, double y)`|按x/y逻辑位移滚动，结果限制在可用滚动范围。|
|`uint64_t get_text_index(double local_x, double local_y) const`|将编辑器文本区局部坐标local_x/local_y映射为UTF-32码点位置；考虑多行及滚动偏移。|
|`bool is_scrollbar_at(double local_x, double local_y) const`|判断控件局部坐标是否命中显示的滚动条。|
|`bool begin_scrollbar_drag(double local_x, double local_y)`|从局部坐标开始滚动条拖动；命中可拖动滚动条时返回true。|
|`void update_scrollbar_drag(double local_x, double local_y)`|用最新局部坐标更新已开始的滚动条拖动。|
|`void end_scrollbar_drag()`|结束滚动条拖动。|
|`void move_vertical_selection(int32_t delta, bool extend)`|按delta行移动活动选择端；extend为true时保留锚点以扩展选区。|
|`void move_selection_line_boundary(bool end, bool extend)`|将活动端移到当前行首或行末，end为true表示行末；extend控制是否扩展选区。|
|`u32string normalize_text(const u32string &value) const`|按换行模式、charset与max_length生成规范文本，保留完整字素。|
|`void clamp_selection()`|将现有选区限制在当前文本与字素边界范围。|
|`void render_text(render_context &context, const render_rectangle_t &inside, uint32_t foreground) const`|在inside矩形中绘制文本、选区和插入点，使用给定foreground。|
|`void render_candidate_list(render_context &context) const`|绘制编辑器本地候选显示；候选内容来自set_composition。|

### `easyvr/control/item_control.h`

项目列表、选中项和行滚动的公共基类。

#### `item_control`

声明：`class item_control : public text_control`。

项目控件基类，构造函数为protected；继承text_control。默认项目为空、selected_index=-1、scroll_offset=0、row_height=32。支持焦点，selected_item为只读optional文字。

继承`text_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`item_collection item_list`|文本项目容器，修改会通知所属项目控件。|
|`event_container<event_data_t &> on_item_list_changed`|文本项目列表变化时触发。|
|`event_container<event_data_t &> on_selection_changed`|选择状态变化时触发；文本编辑器使用start/length，项目与页签使用selected。|
|`event_container<event_data_t &> on_selected_index_changed`|当前选中索引，-1表示未选择改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_scroll_offset_changed`|首个显示项目的索引偏移改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_row_height_changed`|项目行高，逻辑单位且必须大于0改变时触发，属性变化事件通常含property、old和new。|
|`bool is_focusable() const override`|查询控件类型是否可接收焦点；实际焦点还受visible、enabled和窗口模态状态影响。|
|`const vector<u32string> &get_item_list() const`|返回当前集合的只读有序列表；该引用的有效性随所属容器生命周期和后续修改变化。|
|`void set_item_list(const vector<u32string> &value)`|设置有序文本项目列表。|
|`int64_t get_selected_index() const`|读取当前选中索引，-1表示未选择。|
|`virtual void set_selected_index(int64_t value)`|设置当前选中索引，-1表示未选择。|
|`optional<u32string> get_selected_item() const`|读取当前选中文字；未选择时为nullopt。|
|`uint64_t get_scroll_offset() const`|读取首个显示项目的索引偏移。|
|`void set_scroll_offset(uint64_t value)`|设置首个显示项目的索引偏移。|
|`uint64_t get_row_height() const`|读取项目行高，逻辑单位且必须大于0。|
|`void set_row_height(uint64_t value)`|设置项目行高，逻辑单位且必须大于0。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`int64_t selected_index = NO_SELECTION_INDEX`|派生类可访问的当前选中索引，-1表示未选择；常规赋值使用setter以产生变化通知。|
|`uint64_t scroll_offset = 0u`|派生类可访问的首个显示项目的索引偏移；常规赋值使用setter以产生变化通知。|
|`uint64_t row_height = render_style::DEFAULT_ROW_HEIGHT`|派生类可访问的项目行高，逻辑单位且必须大于0；常规赋值使用setter以产生变化通知。|
|`item_control(const u32string &name, const u32string &type)`|构造对象；参数、默认状态和约束见本类型说明。|
|`virtual uint64_t get_maximum_scroll_offset() const`|返回当前项目控件允许的最大首行偏移。|
|`virtual void handle_item_list_changed()`|处理项目列表变化并调整当前选择和显示。|
|`void render_item_list(render_context &context, const render_rectangle_t &rectangle) const`|在rectangle中绘制当前可见项目。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|
|`void process_change_completed(const property_container &previous, const property_container &current) override`|在一轮属性变化完成后对previous/current属性快照执行派生处理。|

### `easyvr/control/item_collection.h`

有序文本项目容器。

#### `item_collection`

声明：`class item_collection`。

有序Unicode文字项目容器，允许相同文字重复。按文字get_index/remove操作第一个匹配项；不存在或位置越界时抛出异常。insert超出末尾时追加。修改列表会同步所属item_control的选择和绘制状态。

|声明|用途与调用语义|
|---|---|
|`explicit item_collection(item_control &owner)`|构造本类型实例；参数含义见本类型说明及签名。|
|`void add(const u32string &item)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`void insert(size_t index, const u32string &item)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`u32string remove(size_t index)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`u32string remove(const u32string &item)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`void clear()`|清空当前容器或记录器。|
|`void assign(const vector<u32string> &item_list)`|用item_list整体替换文本项目列表，并更新选择与显示状态。|
|`size_t get_size() const`|返回集合项数。|
|`bool is_empty() const`|判断容器或事件链是否为空。|
|`bool contains(const u32string &item) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`const u32string &get_item(size_t index) const`|按index返回项目文字只读引用；越界时抛出异常。|
|`const u32string &operator[](size_t index) const`|按0起始位置返回项目文字const引用；越界抛出异常。|
|`size_t get_index(const u32string &item) const`|返回对象或文字在集合中的0起始位置；不存在时抛出异常。|
|`const vector<u32string> &get_item_list() const`|返回当前集合的只读有序列表；该引用的有效性随所属容器生命周期和后续修改变化。|

### `easyvr/control/combobox.h`

列表选择及可选文本编辑的组合框。

#### `combobox`

声明：`class combobox : public item_control`。

继承item_control。默认editable=false、text为空；选中项目时同步text。editable=false时非空text必须与某个项目一致；editable=true时允许列表外文字，不匹配项目时selected_index=-1。get_editor()仅在editable=true时提供可编辑入口。弹出菜单状态由交互管理。

继承`item_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_editable_changed`|组合框是否接受列表外的文本，默认false改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_text_changed`|文本内容改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> &on_text_input`|已接收文本输入时触发。|
|`event_container<event_data_t &> &on_composition_changed`|编辑器本地组合状态变化时触发，data含text、candidate_list和candidate_index。|
|`explicit combobox(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`text_editor *get_editor() override`|读取文本编辑器指针；无编辑器或当前不可编辑时为nullptr。|
|`const text_editor *get_editor() const override`|读取文本编辑器指针；无编辑器或当前不可编辑时为nullptr。|
|`const u32string &get_text() const`|读取文本内容。|
|`void set_text(const u32string &value)`|设置文本内容。|
|`bool get_editable() const`|读取组合框是否接受列表外的文本，默认false。|
|`void set_editable(bool value)`|设置组合框是否接受列表外的文本，默认false。|
|`void set_selected_index(int64_t value) override`|设置当前选中索引，-1表示未选择。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void render_overlay(render_context &context) const override`|绘制控件浮层，例如组合框弹出菜单。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`void handle_item_list_changed() override`|处理项目列表变化并调整当前选择和显示。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

### `easyvr/control/listbox.h`

可滚动的单选列表。

#### `listbox`

声明：`class listbox : public item_control`。

继承item_control，默认行高30；内容超出可见行数时提供纵向滚动条。get_vertical_scrollbar_visible()为只读计算状态。激光对应手柄的摇杆可滚动列表，滚动量随偏转程度变化。

继承`item_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`explicit listbox(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`void end_scrollbar_drag()`|结束滚动条拖动。|
|`bool get_vertical_scrollbar_visible() const`|计算列表是否存在超出可见区域的纵向项目；内容不足时返回false。|
|`bool is_scrollbar_at(double local_x, double local_y) const`|判断控件局部坐标是否命中显示的滚动条。|
|`bool begin_scrollbar_drag(double local_x, double local_y)`|从局部坐标开始滚动条拖动；命中可拖动滚动条时返回true。|
|`void update_scrollbar_drag(double local_x, double local_y)`|用最新局部坐标更新已开始的滚动条拖动。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`uint64_t get_maximum_scroll_offset() const override`|返回当前项目控件允许的最大首行偏移。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|

## 页签与窗口

### `easyvr/control/tabpage.h`

页签内容容器。

#### `tabpage`

声明：`class tabpage : public panel`。

继承panel，用于容纳某一页的控件。页签显示文字存放在tabpage_collection中，通过add(page,text)或set_text修改。页面的有效显示区域由tabcontrol管理。

继承`panel`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`explicit tabpage(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`~tabpage() override`|析构对象，结束其资源或引用的生命周期。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|

### `easyvr/control/tabpage_collection.h`

页面、页签文字及按名称索引的页面容器。

#### `tabpage_entry_t`

声明：`struct tabpage_entry_t`。

|声明|用途与调用语义|
|---|---|
|`tabpage *page = nullptr`|页面指针。|
|`u32string text`|显示文字或IME提交文字，使用UTF-32。|

#### `tabpage_collection`

声明：`class tabpage_collection`。

页面容器的索引、名称唯一性和生命周期规则与control_collection一致。每项同时保存tabpage和页签text；get_page/[]返回页面，get_text返回标题。insert越过末尾时追加，移除页面时自动调整当前选择。

|声明|用途与调用语义|
|---|---|
|`explicit tabpage_collection(tabcontrol &owner)`|构造本类型实例；参数含义见本类型说明及签名。|
|`~tabpage_collection()`|析构对象，结束其资源或引用的生命周期。|
|`size_t get_size() const`|返回集合项数。|
|`bool is_empty() const`|判断容器或事件链是否为空。|
|`bool contains(const tabpage &page) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`bool contains(const u32string &name) const`|查询对象、名称或项目文字是否存在；判定对象时比较具体实例。|
|`tabpage &get_page(size_t index) const`|按index或name返回页面引用；不存在时抛出异常。|
|`tabpage &get_page(const u32string &name) const`|按index或name返回页面引用；不存在时抛出异常。|
|`size_t get_index(const tabpage &page) const`|返回对象或文字在集合中的0起始位置；不存在时抛出异常。|
|`const u32string &get_text(size_t index) const`|按页面位置或页面引用取得页签文字；该文字属于集合条目。|
|`const u32string &get_text(const tabpage &page) const`|按页面位置或页面引用取得页签文字；该文字属于集合条目。|
|`const vector<tabpage_entry_t> &get_item_list() const`|返回当前集合的只读有序列表；该引用的有效性随所属容器生命周期和后续修改变化。|
|`void insert(size_t index, tabpage &page, const u32string &text)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void insert(size_t index, std::shared_ptr<tabpage> page, const u32string &text)`|在index位置插入；index不小于当前数量时追加。具体元素类型、所有权和重名约束见所属容器说明。|
|`void add(tabpage &page, const u32string &text)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`void add(std::shared_ptr<tabpage> page, const u32string &text)`|追加项目；对象引用方式由调用方保证存活，shared_ptr方式由容器保留共享所有权。|
|`std::shared_ptr<tabpage> remove(size_t index)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`std::shared_ptr<tabpage> remove(tabpage &page)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`std::shared_ptr<tabpage> remove(const u32string &name)`|按参数指定的位置、对象或名称移除项目；返回被移除对象或是否成功，具体返回类型见签名。|
|`void clear()`|清空当前容器或记录器。|
|`void set_text(size_t index, const u32string &text)`|按页面位置或页面引用设置页签文字，并触发on_page_text_changed。|
|`void set_text(tabpage &page, const u32string &text)`|按页面位置或页面引用设置页签文字，并触发on_page_text_changed。|
|`tabpage &operator[](size_t index) const`|按0起始位置或名称取得对象引用，行为与get_control/get_page一致。|
|`tabpage &operator[](const u32string &name) const`|按0起始位置或名称取得对象引用，行为与get_control/get_page一致。|

### `easyvr/control/tabcontrol.h`

页签选择、标题外观和页面布局。

#### `tab_position_t`

声明：`enum class tab_position_t`。

|枚举项|含义|
|---|---|
|`top`|页签在上方。|
|`bottom`|页签在下方。|
|`left`|页签在左侧。|
|`right`|页签在右侧。|

#### `tabcontrol`

声明：`class tabcontrol : public container_control`。

继承container_control。tabpage_list管理页面及标题。默认页签在top，tab_size=36，未添加页面时selected_index=-1；添加首个页面后选择有效页面。只显示当前页面内容，悬停强调作用于页签选择区域。tab_font默认Segoe UI、18。窗口正文和tabpage保持各自背景。

继承`container_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`tabpage_collection tabpage_list`|页面容器，页面标题由此容器管理。|
|`event_container<event_data_t &> on_selected_index_changed`|当前选中索引，-1表示未选择改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_position_changed`|页签位于top、bottom、left或right改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_size_changed`|页签条厚度，必须大于0改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_font_changed`|页签字体改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_foreground_color_changed`|未选中页签前景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tab_background_color_changed`|未选中页签背景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_selected_tab_foreground_color_changed`|选中页签前景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_selected_tab_background_color_changed`|选中页签背景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_page_added`|添加页面时触发，data含page、index和text。|
|`event_container<event_data_t &> on_page_removed`|移除页面时触发，data含page和index。|
|`event_container<event_data_t &> on_page_text_changed`|页签标题变化时触发，data含page、old和new。|
|`event_container<event_data_t &> on_selection_changed`|选择状态变化时触发；文本编辑器使用start/length，项目与页签使用selected。|
|`explicit tabcontrol(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`int64_t get_selected_index() const`|读取当前选中索引，-1表示未选择。|
|`void set_selected_index(int64_t value)`|设置当前选中索引，-1表示未选择。|
|`tabpage *get_selected_page() const`|读取当前tabpage指针；未选择时为nullptr。|
|`tab_position_t get_tab_position() const`|读取页签位于top、bottom、left或right。|
|`void set_tab_position(tab_position_t value)`|设置页签位于top、bottom、left或right。|
|`uint64_t get_tab_size() const`|读取页签条厚度，必须大于0。|
|`void set_tab_size(uint64_t value)`|设置页签条厚度，必须大于0。|
|`const font_t &get_tab_font() const`|读取页签字体。|
|`void set_tab_font(const font_t &value)`|设置页签字体。|
|`uint32_t get_tab_foreground_color() const`|读取未选中页签前景色。|
|`void set_tab_foreground_color(uint32_t value)`|设置未选中页签前景色。|
|`uint32_t get_tab_background_color() const`|读取未选中页签背景色。|
|`void set_tab_background_color(uint32_t value)`|设置未选中页签背景色。|
|`uint32_t get_selected_tab_foreground_color() const`|读取选中页签前景色。|
|`void set_selected_tab_foreground_color(uint32_t value)`|设置选中页签前景色。|
|`uint32_t get_selected_tab_background_color() const`|读取选中页签背景色。|
|`void set_selected_tab_background_color(uint32_t value)`|设置选中页签背景色。|
|`vector<control *> get_child_list() const override`|返回全部页面，作为统一的control指针列表。|
|`vector<control *> get_active_child_list() const override`|返回当前选中页面的控件视图；没有活动页面时为空。|
|`bool contains_child(const control &child) const override`|判断给定子控件或名称是否属于本容器。|
|`bool contains_child(const u32string &page_name) const override`|判断给定子控件或名称是否属于本容器。|
|`size_t get_child_count() const override`|返回直接子控件数量。|
|`control &get_child(size_t index) const override`|按0起始位置或名称取得子控件引用。|
|`control &get_child(const u32string &page_name) const override`|按0起始位置或名称取得子控件引用。|
|`size_t get_child_index(const control &child) const override`|取得指定子控件的0起始位置；不属于容器时抛出异常。|
|`void insert_child(size_t index, control &child, const u32string &text) override`|在index处插入子控件并提供集合文字。普通容器使用空text；页签容器将text作为页签标题。超出末尾时追加。|
|`void insert_child(size_t index, std::shared_ptr<control> child, const u32string &text) override`|在index处插入子控件并提供集合文字。普通容器使用空text；页签容器将text作为页签标题。超出末尾时追加。|
|`std::shared_ptr<control> remove_child(control &child) override`|移除并返回子控件。引用添加的对象仍由调用方负责生命周期。|
|`void clear_child_list() override`|移除全部子控件。|
|`void set_child_text(control &child, const u32string &text) override`|设置子对象在集合中的显示文字；主要供tabcontrol的页签标题使用。|
|`const u32string &get_child_collection_name() const override`|返回本容器子集合的属性名称。|
|`const u32string &get_child_reference_name() const override`|返回子对象在集合事件中的引用字段名称。|
|`optional<u32string> get_child_text(const control &child) const override`|返回子对象的集合显示文字；普通控件容器为nullopt。|
|`optional<u32string> get_selected_child_property_name() const override`|返回选中子项的属性名；容器没有选择概念时为nullopt。|
|`optional<int64_t> get_collection_selected_index() const override`|返回集合选中索引；普通容器为nullopt。|
|`control *get_selected_child() const override`|返回选中的子控件指针；没有选中项时为nullptr。|
|`bool is_child_active(const control &child) const override`|判断子控件是否位于当前活动页面。|
|`optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override`|返回容器为child安排的逻辑矩形；无需托管布局时为nullopt。|
|`optional<int64_t> get_selection_index_at(double left, double top, const rectangle_t &rectangle) const override`|查询给定逻辑坐标对应的可选子项索引；未命中时为nullopt。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|
|`void process_change_completed(const property_container &previous, const property_container &current) override`|在一轮属性变化完成后对previous/current属性快照执行派生处理。|

### `easyvr/control/window.h`

VR顶层容器、空间参考、显示、模态及窗口交互。

#### `startup_position_t`

声明：`enum class startup_position_t`，成员为`none`和`center`。

`none`使用配置的初始位置和姿态；`center`在首次获得有效头显姿态时将窗口中心对准视线，窗口平面垂直于视线。距离为`max(1.2, max(physical_width, physical_height))`米，最小1.2m，大窗口自适应放远。启动定位只应用一次，后续隐藏和显示保留当前位姿。模态窗口再置于父窗口前方；辅助输入窗口保持input_ui定位。

在`startup_position_t::none`且position和rotation均为零时，world窗口左上角使用初始正前方参考中心。默认center在首次有效头显姿态到达后按头显姿态定位。

#### `window`

声明：`class window : public container_control`。

继承container_control。默认rect={0,0,640,360}、visible=false、title=name、标题字体Segoe UI/20、physical_scale=1.0倍、position和rotation全0、reference_object为world；标题栏、关闭按钮、移动和缩放均开启，跟踪菜单默认包含world/body/left/right/head。rect.left/top对顶层空间位置无作用。窗口实际宽度为`rect.width * physical_scale / 1000`米，高度为`rect.height * physical_scale / 1000`米。可移动且尺寸足够时，正文外侧预留控制环；正文起点通过get_content_top()查询。普通单手侧握执行远距离移动与旋转，双手分别抓住两个控制环块执行受约束旋转。关闭与隐藏是不同生命周期操作，get_closed()用于判断关闭结果。

首次show仅在未显式调用set_physical_scale时继承创建来源窗口的缩放。显式设置的值优先，包括1.0。show_dialog只禁用直接父窗口；取消关闭时保持模态关系，成功关闭后恢复父窗口交互。模态窗口在World中置于前方，可独立拖动。

继承`container_control`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`event_container<event_data_t &> on_title_changed`|窗口标题文字，默认等于name改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_title_foreground_color_changed`|窗口标题文字前景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_title_background_color_changed`|窗口标题栏背景色改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_title_font_changed`|窗口标题字体改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_icon_changed`|标题图标对象改变或清空时触发。|
|`event_container<event_data_t &> on_rotation_changed`|相对reference_object的XYZ欧拉旋转，单位度改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_reference_object_changed`|空间参考目标改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_show_title_bar_changed`|是否显示窗口标题栏改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_tracking_mode_set_changed`|标题栏跟踪菜单的模式集合；空集合隐藏切换按钮改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_show_close_button_changed`|是否显示标题栏关闭按钮改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_movable_changed`|是否允许交互移动和控制环旋转改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_resizable_changed`|是否允许交互改变逻辑尺寸改变时触发，属性变化事件通常含property、old和new。|
|`event_container<event_data_t &> on_curvature_adjustable_changed`|曲率交互开关变化时触发。|
|`event_container<event_data_t &> on_load`|窗口首次显示加载时触发一次。|
|`event_container<event_data_t &> on_shown`|窗口显示时触发。|
|`event_container<event_data_t &> on_hidden`|窗口隐藏时触发。|
|`event_container<event_data_t &> on_closing`|关闭前触发；向data插入bool类型cancel=true可取消可取消的关闭。|
|`event_container<event_data_t &> on_closed`|窗口关闭完成时触发。|
|`event_container<event_data_t &> on_dialog_finished`|模态窗口完成时触发，可读取窗口dialog_result。|
|`event_container<event_data_t &> on_render_failed`|窗口提交或渲染失败时触发，附带错误数据。|
|`event_container<event_data_t &> on_tracking_lost`|窗口空间参考跟踪丢失时触发。|
|`event_container<event_data_t &> on_tracking_restored`|窗口空间参考跟踪恢复时触发。|
|`event_container<event_data_t &> on_activated`|窗口成为当前活动窗口时触发。|
|`event_container<event_data_t &> on_deactivated`|窗口失去活动状态时触发。|
|`event_container<event_data_t &> on_move_start`|窗口交互移动或旋转开始时触发。|
|`event_container<event_data_t &> on_move_end`|窗口交互移动或旋转结束时触发，cancelled说明结束原因。|
|`event_container<event_data_t &> on_resize_start`|窗口交互缩放开始时触发。|
|`event_container<event_data_t &> on_resize_end`|窗口交互缩放结束时触发。|
|`explicit window(const u32string &name)`|按不可变Unicode名称name创建实例；其他属性使用各自setter配置。|
|`void set_visible(bool value) override`|设置可见状态。|
|`const u32string &get_title() const`|读取窗口标题文字，默认等于name。|
|`void set_title(const u32string &value)`|设置窗口标题文字，默认等于name。|
|`uint32_t get_title_foreground_color() const`|读取窗口标题文字前景色。|
|`void set_title_foreground_color(uint32_t value)`|设置窗口标题文字前景色。|
|`uint32_t get_title_background_color() const`|读取窗口标题栏背景色。|
|`void set_title_background_color(uint32_t value)`|设置窗口标题栏背景色。|
|`const font_t &get_title_font() const`|读取窗口标题字体。|
|`void set_title_font(const font_t &value)`|设置窗口标题字体。|
|`const std::shared_ptr<const drawing_image> &get_icon() const`|读取标题栏左侧的图标对象，默认使用原生图标。|
|`void set_icon(std::shared_ptr<const drawing_image> value)`|设置图标；图像等比缩放并垂直居中，为标题文字保留其后的区域；传入nullptr清空图标并恢复标题左侧布局。|
|`static std::shared_ptr<const drawing_image> get_default_icon()`|读取原生默认图标；传给set_icon恢复默认值。|
|`double get_physical_scale() const`|读取缩放倍数，必须为有限正数。|
|`void set_physical_scale(double value)`|设置缩放倍数，必须为有限正数。|
|`double get_physical_width() const`|读取实际宽度，单位米，等于`rect.width * physical_scale / 1000`。|
|`startup_position_t get_startup_position() const`|读取启动定位方式，默认center。|
|`void set_startup_position(startup_position_t value)`|设置启动定位方式，接受none或center。|
|`bool get_curvature_adjustable() const`|读取是否允许交互调整曲率，默认true。|
|`void set_curvature_adjustable(bool value)`|设置曲率调整开关，控制左下角调整入口。|
|`event_container<event_data_t &> on_startup_position_changed`|启动定位方式改变时触发。|
|`event_container<event_data_t &> on_curvature_adjustable_changed`|曲率交互调整开关改变时触发。|
|`const vec3_t &get_position() const`|读取相对reference_object的位置偏移，单位米。|
|`void set_position(const vec3_t &value)`|设置相对reference_object的位置偏移，单位米。|
|`const vec3_t &get_rotation() const`|读取相对reference_object的XYZ欧拉旋转，单位度。|
|`void set_rotation(const vec3_t &value)`|设置相对reference_object的XYZ欧拉旋转，单位度。|
|`const reference_object_t &get_reference_object() const`|读取空间参考目标。|
|`void set_reference_object(const reference_object_t &value)`|设置空间参考目标。|
|`bool get_show_title_bar() const`|读取是否显示窗口标题栏。|
|`void set_show_title_bar(bool value)`|设置是否显示窗口标题栏。|
|`const std::set<reference_object_type_t> &get_tracking_mode_set() const`|读取标题栏跟踪菜单的模式集合；空集合隐藏切换按钮。|
|`void set_tracking_mode_set(const std::set<reference_object_type_t> &value)`|设置标题栏跟踪菜单的模式集合；空集合隐藏切换按钮。|
|`double get_content_top() const override`|读取正文起始的逻辑top偏移。|
|`bool get_show_close_button() const`|读取是否显示标题栏关闭按钮。|
|`void set_show_close_button(bool value)`|设置是否显示标题栏关闭按钮。|
|`bool get_movable() const`|读取是否允许交互移动和控制环旋转。|
|`void set_movable(bool value)`|设置是否允许交互移动和控制环旋转。|
|`bool get_resizable() const`|读取是否允许交互改变逻辑尺寸。|
|`void set_resizable(bool value)`|设置是否允许交互改变逻辑尺寸。|
|`bool get_curvature_adjustable() const`|读取曲率交互开关，默认true。|
|`void set_curvature_adjustable(bool value)`|设置左下角曲率按钮的显示与交互；关闭时立即取消当前曲率拖动和摇杆调整，重新开启后松开trigger再按可开始调整。|
|`double get_physical_height() const`|读取按rect宽高比计算的实际高度，单位米。|
|`void render(render_context &context) const override`|使用context绘制控件正文。派生类可重载以实现自定义外观。|
|`void get_property_container(property_container &result) const override`|将本对象及基类属性表中登记的可读属性写入result。推荐传入空容器，避免重复键。|
|`void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override`|按各级属性表设置存在的可写属性。error_list为nullptr时直接抛出异常；提供列表时记录异常。已成功赋值的属性保留，不构成回滚事务。|
|`~window() override`|析构对象，结束其资源或引用的生命周期。|
|`void show()`|显示窗口；首次显示触发load，显示状态变化触发shown。|
|`void hide()`|隐藏窗口并释放相关捕获、焦点和输入界面；保留控件对象供再次显示。|
|`bool close(const json &result = "cancel", bool force = false)`|请求关闭窗口，result默认为JSON字符串cancel；force=true时忽略closing事件的取消标记。返回窗口是否实际关闭。|
|`void activate()`|激活本对象所属窗口；窗口重载激活自身。|
|`std::shared_ptr<dialog_future> show_dialog(window &owner_window)`|以owner_window为所属窗口显示模态窗口，返回shared_ptr<dialog_future>。模态窗口只禁用直接父窗口；其它同会话窗口继续交互。|
|`bool get_loaded() const`|读取窗口是否完成首次加载。|
|`bool get_closed() const`|读取窗口是否已关闭。|
|`bool get_dialog_active() const`|读取窗口是否正在模态显示。|
|`const json &get_dialog_result() const`|读取窗口最近的模态返回结果。|
|`void set_size(uint64_t width, uint64_t height)`|设置窗口rect.width和rect.height，单位为逻辑单位且均须大于0。|
|`void reparent(const reference_object_t &reference, bool keep_world = true)`|更换空间参考，默认keep_world=true保持世界位姿；参考窗口必须有效且引用链不能成环。|
|`std::optional<pose_t> get_world_transform() const`|返回当前可求得的世界位姿；跟踪参考不可用时为nullopt。|
|`bool get_auxiliary() const`|读取窗口是否为辅助输入表面。|
|`void set_auxiliary(bool value)`|设置窗口是否为辅助输入表面。|
|`template <typename callback_type> static constexpr void visit_property_table(callback_type &&callback)`|编译期枚举当前类自身的属性项，回调参数为名称、getter、setter；只读项的setter为nullptr。需要完整继承属性时逐级访问，或调用get_property_container。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`u32string title`|派生类可访问的窗口标题文字，默认等于name；常规赋值使用setter以产生变化通知。|
|`uint32_t title_foreground_color = render_style::SELECTED_TEXT_FOREGROUND_COLOR`|派生类可访问的窗口标题文字前景色；常规赋值使用setter以产生变化通知。|
|`uint32_t title_background_color = render_style::WINDOW_TITLE_BACKGROUND_COLOR`|派生类可访问的窗口标题栏背景色；常规赋值使用setter以产生变化通知。|
|`font_t title_font`|派生类可访问的窗口标题字体；常规赋值使用setter以产生变化通知。|
|`std::shared_ptr<const drawing_image> icon`|标题图标，默认使用原生图标；派生类通过set_icon赋值以更新绘制并触发事件。|
|`double physical_scale = render_style::DEFAULT_PHYSICAL_SCALE`|派生类可访问的缩放倍数；必须为有限正数；常规赋值使用setter以产生变化通知。|
|`vec3_t position`|派生类可访问的相对reference_object的位置偏移，单位米；常规赋值使用setter以产生变化通知。|
|`vec3_t rotation`|派生类可访问的相对reference_object的XYZ欧拉旋转，单位度；常规赋值使用setter以产生变化通知。|
|`reference_object_t reference_object`|派生类可访问的空间参考目标；常规赋值使用setter以产生变化通知。|
|`bool show_title_bar = true`|派生类可访问的是否显示窗口标题栏；常规赋值使用setter以产生变化通知。|
|`std::set<reference_object_type_t> tracking_mode_set{reference_object_type_t::world, reference_object_type_t::body, reference_object_type_t::left, reference_object_type_t::right, reference_object_type_t::head}`|派生类可访问的标题栏跟踪菜单的模式集合；空集合隐藏切换按钮；常规赋值使用setter以产生变化通知。|
|`bool show_close_button = true`|派生类可访问的是否显示标题栏关闭按钮；常规赋值使用setter以产生变化通知。|
|`bool movable = true`|派生类可访问的是否允许交互移动和控制环旋转；常规赋值使用setter以产生变化通知。|
|`bool resizable = true`|派生类可访问的是否允许交互改变逻辑尺寸；常规赋值使用setter以产生变化通知。|
|`bool curvature_adjustable = true`|曲率交互开关；派生类通过set_curvature_adjustable赋值以同步取消捕获并触发事件。|
|`void process_property_change(event_data_t &event) override`|处理当前类负责的单项属性变化；派生扩展需按继承关系保留基类处理。|
|`bool get_is_visual_property(const u32string &key) const override`|判断指定属性是否影响绘图，供派生类区分空间更新和内容更新。|
|`void render_window_frame(render_context &context, bool spatial_handle) const`|复用标题、图标、参考选择器、角部按钮及正文绘制；spatial_handle控制八个VR旋转块，设计预览传false。|

参考目标支持world、body、head、left、right、window和input_ui。标题栏tracking_mode_set面向world/body/head/left/right；引用其他窗口时使用reference_object_t。world/body下可执行普通窗口抓取。正文布局应查询get_content_top()，以适配标题栏和控制环占用。

### `easyvr/client/dialog_future.h`

模态窗口完成状态与结果等待接口。

#### `dialog_future`

声明：`class dialog_future`。

由window::show_dialog返回，构造不公开。所有等待与查询应在所属UI线程进行；get_result和wait_for等待期间继续处理事件，调用代码要允许重入。结果类型为json。

|声明|用途与调用语义|
|---|---|
|`bool is_done() const`|查询模态结果是否完成，要求在所属UI线程调用。|
|`bool wait_for(std::chrono::milliseconds timeout)`|在当前UI线程继续处理消息并等待至timeout；完成返回true，超时返回false。|
|`json get_result()`|等待并返回模态JSON结果；等待期间继续处理所属UI消息。|
|`void finish(const json &value)`|用value完成结果，已完成时保持原结果；通常由窗口关闭流程调用。|

## 自定义绘图

### `easyvr/render/render_context.h`

自定义控件使用的绘图和交互状态查询接口。

#### `render_rectangle_t`

声明：`struct render_rectangle_t`。

浮点逻辑矩形，left/top/width/height均为double，默认0。供绘图和裁剪使用。

|声明|用途与调用语义|
|---|---|
|`double left = 0.0`|矩形左边或命中点的横坐标。|
|`double top = 0.0`|矩形上边或命中点的纵坐标。|
|`double width = 0.0`|矩形宽度或图像像素宽度。|
|`double height = 0.0`|矩形高度或图像像素高度。|

#### `render_context`

声明：`class render_context`。

自定义控件render/render_overlay收到的抽象绘图上下文。矩形、坐标、半径和线宽使用逻辑单位；颜色为0xRRGGBBAA。纯虚函数由具体上下文提供，普通控件直接调用。通过静态类型调用时，默认参数以该类型的声明为准。

|声明|用途与调用语义|
|---|---|
|`virtual ~render_context() = default`|析构对象，结束其资源或引用的生命周期。|
|`virtual render_rectangle_t get_rectangle(const control &item) const = 0`|取得控件在当前窗口中的逻辑绘制矩形。|
|`virtual render_rectangle_t get_popup_rectangle(const item_control &item) const = 0`|取得项目控件弹出区域矩形。|
|`virtual bool is_hovered(const control &item) const = 0`|查询激光是否悬停在控件或其指定矩形内。|
|`virtual bool is_hovered(const control &item, const render_rectangle_t &rectangle) const = 0`|查询激光是否悬停在控件或其指定矩形内。|
|`virtual bool is_focused(const control &item) const = 0`|查询控件的视觉焦点；输入排空等待期间可为false，此时逻辑焦点仍可能保留。|
|`virtual bool is_blinking() const = 0`|查询本帧插入点是否处于显示周期。|
|`virtual bool is_active(const window &item) const = 0`|查询窗口是否为当前激活窗口。|
|`virtual bool is_blocked(const window &item) const = 0`|查询窗口是否受模态关系阻挡。|
|`virtual bool is_close_button_hovered(const window &item) const = 0`|查询窗口关闭按钮是否处于悬停状态。|
|`virtual int64_t get_hovered_item(const item_control &item) const = 0`|取得激光指向项目的索引；未命中时为-1。|
|`virtual double measure(const u32string &text, const font_t &font) = 0`|测量Unicode文本在指定字体下的逻辑宽度。|
|`virtual void fill(const render_rectangle_t &rectangle, uint32_t color) = 0`|以color填充矩形；坐标为逻辑单位。|
|`virtual void outline(const render_rectangle_t &rectangle, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0`|绘制矩形轮廓，thickness为正线宽。|
|`virtual void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness = render_style::FOCUSED_OUTLINE_THICKNESS) = 0`|绘制(x1,y1)到(x2,y2)的线段，使用color和正线宽thickness。|
|`virtual void draw_text(const u32string &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool center = false) = 0`|在给定矩形中绘制文本；center为true时居中，字体、字号和样式由对应参数指定。|
|`virtual void push_clip(const render_rectangle_t &rectangle) = 0`|压入矩形裁剪范围；后续绘图受当前裁剪范围约束。|
|`virtual void pop_clip() = 0`|弹出最近压入的裁剪范围；须与push_clip成对使用。|
|`virtual void render_child_list(const window &item) = 0`|按当前容器顺序绘制窗口子控件。|
|`virtual void render_overlay_list(const window &item) = 0`|绘制窗口内控件浮层。|
|`virtual void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color) = 0`|填充以(center_x,center_y)为中心、半径为radius_x/radius_y的椭圆。|
|`virtual void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0`|绘制椭圆轮廓；半径与线宽均需满足绘图参数约束。|
|`virtual void fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) = 0`|填充矩形，radius_x/radius_y指定圆角半径。|
|`virtual void outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0`|绘制圆角矩形轮廓。|
|`virtual void draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity = 1.0) = 0`|将RGBA图像缩放绘制到目标矩形，opacity范围为0至1。|
|`virtual void fill_path(const drawing_path &path, uint32_t color) = 0`|按路径的填充规则填充路径。|
|`virtual void outline_path(const drawing_path &path, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0`|按thickness绘制路径轮廓。|
|`void fill_circle(double center_x, double center_y, double radius, uint32_t color)`|填充圆；radius为半径。|
|`void draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS)`|绘制圆轮廓；radius为半径，thickness为线宽。|
|`static render_rectangle_t get_inset_rectangle(render_rectangle_t rectangle, double left_padding, double right_padding, double top_padding = 0.0, double bottom_padding = 0.0)`|按给定四边内边距或控件及左右边距返回内缩矩形。|
|`render_rectangle_t get_inset_rectangle(const control &item, double left_padding, double right_padding) const`|按给定四边内边距或控件及左右边距返回内缩矩形。|
|`void draw_control(const control &item, bool highlight = true)`|绘制控件背景和边框；highlight控制是否显示交互强调。|
|`uint32_t get_foreground(const text_control &item) const`|返回文字控件当前状态适用的前景色。|

### `drawing_image.h`

不可变的RGBA图像值。

#### `drawing_image`

声明：`class drawing_image`。

全局命名空间中的不可变图像。构造接收width、height和RGBA字节数组，每像素4字节，按行排列；字节数必须与宽高一致。getter只读。

|声明|用途与调用语义|
|---|---|
|`drawing_image(uint64_t width, uint64_t height, std::vector<uint8_t> pixel_data)`|构造对象；参数、默认状态和约束见本类型说明。|
|`static std::shared_ptr<drawing_image> load_file(const std::filesystem::path &path)`|加载系统支持的图像文件，ICO选取最大图像帧。|
|`static std::shared_ptr<drawing_image> load_memory(std::span<const uint8_t> data)`|从完整编码图像字节加载。|
|`static std::shared_ptr<drawing_image> load_ico(std::span<const uint8_t> data)`|检查ICO文件头并从内存加载图标。|
|`std::vector<uint8_t> encode_ico() const`|无损编码PNG并封入单图ICO，保留RGBA像素；宽高各为1～256像素。|
|`uint64_t get_width() const`|读取图像像素宽度。|
|`uint64_t get_height() const`|读取图像像素高度。|
|`const std::vector<uint8_t> &get_pixel_data() const`|读取RGBA像素字节数组。|

### `drawing_path.h`

路径片段、填充规则和可链式构建的二维路径。

#### `drawing_path_operation_t`

声明：`enum class drawing_path_operation_t : uint8_t`。

|枚举项|含义|
|---|---|
|`move = 0u`|移动到起点，value_list[0..1]为x/y。|
|`line = 1u`|直线到终点，value_list[0..1]为x/y。|
|`quadratic = 2u`|二次曲线，value_list[0..3]为控制点和终点。|
|`cubic = 3u`|三次曲线，value_list[0..5]为两个控制点和终点。|
|`arc = 4u`|椭圆弧，value_list[0..4]为终点x/y、半径x/y、旋转度数，另用clockwise/large_arc。|
|`close = 5u`|闭合当前子路径。|

#### `drawing_fill_rule_t`

声明：`enum class drawing_fill_rule_t : uint8_t`。

|枚举项|含义|
|---|---|
|`even_odd = 0u`|奇偶填充规则。|
|`non_zero = 1u`|非零绕数填充规则。|

#### `drawing_path_segment_t`

声明：`struct drawing_path_segment_t`。

|声明|用途与调用语义|
|---|---|
|`drawing_path_operation_t operation = drawing_path_operation_t::move`|本路径片段的操作类型。|
|`std::array<double, 6u> value_list{}`|路径片段的坐标与参数数组，容量为6。|
|`bool clockwise = true`|圆弧是否顺时针。|
|`bool large_arc = false`|圆弧是否采用大于半圈的路径。|

value_list的实际使用位置由operation确定；move/line使用前2项，quadratic使用前4项，cubic使用6项，arc使用前5项。未使用项保持默认值即可。

#### `drawing_path`

声明：`class drawing_path`。

全局命名空间中的路径构建器。move_to/line_to/曲线/arc_to/close均返回drawing_path &，可链式调用。默认填充规则even_odd；clear清空片段。坐标需有限，半径非负，路径应从有效起点开始。

|声明|用途与调用语义|
|---|---|
|`drawing_path()`|构造本类型实例；参数含义见本类型说明及签名。|
|`const std::vector<drawing_path_segment_t> &get_segment_list() const`|读取路径片段只读列表。|
|`drawing_fill_rule_t get_fill_rule() const`|读取路径填充规则。|
|`void set_fill_rule(drawing_fill_rule_t value)`|设置路径填充规则。|
|`void clear()`|清空路径片段，保留当前填充规则。|
|`drawing_path &move_to(double x, double y)`|开始或移动到(x,y)的新路径起点，返回当前路径引用以链式调用。|
|`drawing_path &line_to(double x, double y)`|从当前点连接直线到(x,y)，返回当前路径引用。|
|`drawing_path &quadratic_to(double control_x, double control_y, double end_x, double end_y)`|追加二次贝塞尔曲线，control为控制点、end为终点，返回当前路径引用。|
|`drawing_path &cubic_to(double control1_x, double control1_y, double control2_x, double control2_y, double end_x, double end_y)`|追加三次贝塞尔曲线，control1/control2为控制点、end为终点，返回当前路径引用。|
|`drawing_path &arc_to(double end_x, double end_y, double radius_x, double radius_y, double rotation_degree = 0.0, bool clockwise = true, bool large_arc = false)`|追加到(end_x,end_y)的椭圆弧；radius为半径，rotation_degree为角度，clockwise和large_arc选择弧方向与大小。|
|`drawing_path &close()`|将当前子路径闭合，返回当前drawing_path引用。|

### `drawing_buffer.h`

独立绘图命令记录器。

#### `drawing_buffer`

声明：`class drawing_buffer`。

全局命名空间中的独立绘图记录器。get_command_list返回只读JSON数组，clear清空命令并重置裁剪层级。push_clip/pop_clip应配对，pop_clip无可弹出层级时抛出invalid_drawing_path。draw_text的窄字符串明确使用UTF-8。

|声明|用途与调用语义|
|---|---|
|`drawing_buffer()`|构造本类型实例；参数含义见本类型说明及签名。|
|`void clear()`|清空全部绘图命令并重置裁剪层级。|
|`const nlohmann::json &get_command_list() const`|读取记录的JSON绘图命令数组。|
|`void fill(double left, double top, double width, double height, uint32_t color)`|以color填充矩形；坐标为逻辑单位。|
|`void outline(double left, double top, double width, double height, uint32_t color, double thickness)`|绘制矩形轮廓，thickness为正线宽。|
|`void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness)`|绘制(x1,y1)到(x2,y2)的线段，使用color和正线宽thickness。|
|`void draw_text(std::string_view text, std::string_view family, uint64_t size, bool bold, bool italic, double left, double top, double width, double height, uint32_t color, bool center)`|将UTF-8 text按UTF-8字体名family绘制到矩形；size须大于0，bold/italic为样式，center控制居中。|
|`void push_clip(double left, double top, double width, double height)`|压入矩形裁剪范围；后续绘图受当前裁剪范围约束。|
|`void pop_clip()`|弹出最近裁剪区域；没有匹配的push_clip时抛出异常。|
|`void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color)`|填充以(center_x,center_y)为中心、半径为radius_x/radius_y的椭圆。|
|`void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)`|绘制椭圆轮廓；半径与线宽均需满足绘图参数约束。|
|`void fill_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color)`|填充矩形，radius_x/radius_y指定圆角半径。|
|`void outline_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color, double thickness = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)`|绘制圆角矩形轮廓。|
|`void draw_image(double left, double top, double width, double height, uint64_t image_width, uint64_t image_height, std::span<const uint8_t> pixel_data, double opacity = 1.0)`|将image_width×image_height、RGBA每像素4字节的pixel_data绘制到目标矩形，opacity为0至1。|
|`void fill_path(const drawing_path &path, uint32_t color)`|按路径的填充规则填充路径。|
|`void outline_path(const drawing_path &path, uint32_t color, double thickness = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)`|按thickness绘制路径轮廓。|
|`void fill_circle(double center_x, double center_y, double radius, uint32_t color)`|填充圆；radius为半径。|
|`void draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)`|绘制圆轮廓；radius为半径，thickness为线宽。|

### `easyvr/render/command_renderer.h`

render_context的具体记录器及绘图节点类型。

#### `render_node_t`

声明：`struct render_node_t`。

|声明|用途与调用语义|
|---|---|
|`uint64_t id = 0u`|绘图节点编号。|
|`json command_list = json::array()`|该节点的JSON绘图命令数组。|

#### `command_renderer`

声明：`class command_renderer : public render_context`。

公开的render_context具体实现，构造时提供ui_runtime、window及blink状态。提供全部render_context虚函数实现，并通过get_node_list取得绘图节点。普通控件优先依赖render_context以便复用。

继承`render_context`的全部public属性访问、方法和事件；下表列出本类型自身声明或覆盖的成员。

|声明|用途与调用语义|
|---|---|
|`command_renderer(ui_runtime &runtime, const window &surface, bool blink)`|构造对象；参数、默认状态和约束见本类型说明。|
|`std::vector<render_node_t> get_node_list()`|完成并返回记录的render_node_t列表。|
|`render_rectangle_t get_rectangle(const control &item) const override`|取得控件在当前窗口中的逻辑绘制矩形。|
|`render_rectangle_t get_popup_rectangle(const item_control &item) const override`|取得项目控件弹出区域矩形。|
|`bool is_hovered(const control &item) const override`|查询激光是否悬停在控件或其指定矩形内。|
|`bool is_hovered(const control &item, const render_rectangle_t &rectangle) const override`|查询激光是否悬停在控件或其指定矩形内。|
|`bool is_focused(const control &item) const override`|查询控件的视觉焦点；输入排空等待期间可为false，此时逻辑焦点仍可能保留。|
|`bool is_blinking() const override`|查询本帧插入点是否处于显示周期。|
|`bool is_active(const window &item) const override`|查询窗口是否为当前激活窗口。|
|`bool is_blocked(const window &item) const override`|查询窗口是否受模态关系阻挡。|
|`bool is_close_button_hovered(const window &item) const override`|查询窗口关闭按钮是否处于悬停状态。|
|`int64_t get_hovered_item(const item_control &item) const override`|取得激光指向项目的索引；未命中时为-1。|
|`double measure(const std::u32string &value, const font_t &face) override`|测量Unicode文本在指定字体下的逻辑宽度。|
|`void fill(const render_rectangle_t &rectangle, uint32_t color) override`|以color填充矩形；坐标为逻辑单位。|
|`void outline(const render_rectangle_t &rectangle, uint32_t color, double thickness) override`|绘制矩形轮廓，thickness为正线宽。|
|`void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness) override`|绘制(x1,y1)到(x2,y2)的线段，使用color和正线宽thickness。|
|`void draw_text(const std::u32string &value, const font_t &face, const render_rectangle_t &rectangle, uint32_t color, bool center) override`|在给定矩形中绘制文本；center为true时居中，字体、字号和样式由对应参数指定。|
|`void push_clip(const render_rectangle_t &rectangle) override`|压入矩形裁剪范围；后续绘图受当前裁剪范围约束。|
|`void pop_clip() override`|弹出最近压入的裁剪范围；须与push_clip成对使用。|
|`void render_child_list(const window &item) override`|按当前容器顺序绘制窗口子控件。|
|`void render_overlay_list(const window &item) override`|绘制窗口内控件浮层。|
|`void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color) override`|填充以(center_x,center_y)为中心、半径为radius_x/radius_y的椭圆。|
|`void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override`|绘制椭圆轮廓；半径与线宽均需满足绘图参数约束。|
|`void fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) override`|填充矩形，radius_x/radius_y指定圆角半径。|
|`void outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override`|绘制圆角矩形轮廓。|
|`void draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity = 1.0) override`|将RGBA图像缩放绘制到目标矩形，opacity范围为0至1。|
|`void fill_path(const drawing_path &path, uint32_t color) override`|按路径的填充规则填充路径。|
|`void outline_path(const drawing_path &path, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override`|按thickness绘制路径轮廓。|

### `easyvr/render/render_style.h`

默认颜色、尺寸、线宽和布局常量。

#### `render_style`

声明：`class render_style`。

|声明|用途与调用语义|
|---|---|
|`static constexpr uint32_t CONTROL_BACKGROUND_COLOR = 0x162738ffu`|普通控件默认背景色。|
|`static constexpr uint32_t TEXT_FOREGROUND_COLOR = 0xd1def0ffu`|默认文字前景色。|
|`static constexpr uint32_t SELECTED_TEXT_FOREGROUND_COLOR = 0xffffffffu`|选中内容文字色。|
|`static constexpr uint32_t WINDOW_BACKGROUND_COLOR = 0x0d1624ffu`|窗口默认背景色。|
|`static constexpr uint32_t HOVER_OVERLAY_COLOR = 0x469eff55u`|悬停叠加色。|
|`static constexpr uint32_t FOCUSED_OUTLINE_COLOR = 0x7bc9ffffu`|焦点边框色。|
|`static constexpr uint32_t HOVERED_OUTLINE_COLOR = 0x63b4ffffu`|悬停边框色。|
|`static constexpr uint32_t NORMAL_OUTLINE_COLOR = 0x45617dffu`|普通边框色。|
|`static constexpr uint32_t SELECTED_ITEM_BACKGROUND_COLOR = 0x316b9affu`|选中项目背景色。|
|`static constexpr uint32_t HOVERED_ITEM_BACKGROUND_COLOR = 0x5eacff66u`|悬停项目背景色。|
|`static constexpr uint32_t ITEM_LIST_OUTLINE_COLOR = 0x567a9cffu`|项目列表轮廓色。|
|`static constexpr uint32_t TEXT_SELECTION_BACKGROUND_COLOR = 0x3679bcddu`|文本选区背景色。|
|`static constexpr uint32_t CLOSE_BUTTON_HOVER_COLOR = 0xc84e64ffu`|关闭按钮悬停色。|
|`static constexpr uint32_t WINDOW_OUTLINE_COLOR = 0x5f87a9ffu`|窗口轮廓色。|
|`static constexpr uint32_t BLOCKED_WINDOW_OVERLAY_COLOR = 0x00000088u`|模态阻挡遮罩色。|
|`static constexpr uint32_t COLOR_RGB_MASK = 0xffffff00u`|提取高24位RGB的位掩码。|
|`static constexpr uint32_t COLOR_ALPHA_MASK = 0x000000ffu`|提取低8位Alpha的位掩码。|
|`static constexpr uint32_t DISABLED_ALPHA_DIVISOR = 2u`|禁用状态透明度分母。|
|`static constexpr uint64_t DEFAULT_TAB_SIZE = 36u`|默认页签条厚度。|
|`static constexpr uint64_t DEFAULT_ROW_HEIGHT = 32u`|默认项目行高。|
|`static constexpr uint64_t DEFAULT_WINDOW_WIDTH = 640u`|默认窗口逻辑宽度。|
|`static constexpr uint64_t DEFAULT_WINDOW_HEIGHT = 360u`|默认窗口逻辑高度。|
|`static constexpr uint64_t WINDOW_TITLE_FONT_SIZE = uint64_t{20u}`|默认标题逻辑字号。|
|`static constexpr double DEFAULT_PHYSICAL_SCALE = 1.0`|默认窗口实际宽度，单位米。|
|`static constexpr double NORMAL_OUTLINE_THICKNESS = 1.0`|普通轮廓线宽。|
|`static constexpr double FOCUSED_OUTLINE_THICKNESS = 2.0`|焦点轮廓线宽。|
|`static constexpr double TEXT_HORIZONTAL_PADDING = 10.0`|文字水平内边距。|
|`static constexpr double BUTTON_HORIZONTAL_PADDING = 6.0`|按钮文字水平内边距。|
|`static constexpr double COMBOBOX_BUTTON_WIDTH = 48.0`|组合框下拉按钮宽度。|
|`static constexpr double COMBOBOX_ARROW_CENTER_OFFSET = 24.0`|下拉箭头中心偏移。|
|`static constexpr double COMBOBOX_ARROW_HORIZONTAL_RADIUS = 8.0`|下拉箭头水平半径。|
|`static constexpr double COMBOBOX_ARROW_VERTICAL_RADIUS = 4.0`|下拉箭头垂直半径。|
|`static constexpr double COMBOBOX_ARROW_THICKNESS = 3.0`|下拉箭头线宽。|
|`static constexpr double TEXTBOX_SCROLL_PADDING = 4.0`|文本框滚动内边距。|
|`static constexpr double TEXTBOX_SELECTION_VERTICAL_PADDING = 5.0`|文本选区垂直留白。|
|`static constexpr double TEXTBOX_TEXT_TRAILING_PADDING = 2.0`|文本行尾留白。|
|`static constexpr double TEXTBOX_CARET_VERTICAL_PADDING = 7.0`|插入点垂直留白。|
|`static constexpr double TEXTBOX_CARET_THICKNESS = 2.0`|插入点线宽。|
|`static constexpr double TEXTBOX_LINE_HEIGHT_RATIO = 1.4`|文本行高相对字号的比例。|
|`static constexpr double SCROLLBAR_WIDTH = 12.0`|文本编辑滚动条宽度。|
|`static constexpr double SCROLLBAR_MINIMUM_THUMB_SIZE = 18.0`|滚动条滑块最小长度。|
|`static constexpr uint32_t SCROLLBAR_TRACK_COLOR = 0x0d1624ffu`|滚动条轨道色。|
|`static constexpr uint32_t SCROLLBAR_THUMB_COLOR = 0x5f87a9ffu`|滚动条滑块色。|
|`static constexpr double WINDOW_TITLE_HEIGHT = 48.0`|标题栏逻辑高度。|
|`static constexpr double WINDOW_TITLE_LEFT_PADDING = 16.0`|标题文字左侧留白。|
|`static constexpr double WINDOW_TITLE_RIGHT_PADDING = 56.0`|标题文字右侧留白。|
|`static constexpr double WINDOW_CLOSE_BUTTON_WIDTH = 48.0`|关闭按钮宽度。|
|`static constexpr double WINDOW_TRACKING_BUTTON_WIDTH = 48.0`|跟踪切换按钮宽度。|
|`static constexpr double WINDOW_TRACKING_POPUP_WIDTH = 160.0`|跟踪选择菜单宽度。|
|`static constexpr double WINDOW_TRACKING_ROW_HEIGHT = 32.0`|跟踪选择菜单行高。|
|`static constexpr double WINDOW_CLOSE_ICON_NEAR_OFFSET = 15.0`|关闭图标近侧端点偏移。|
|`static constexpr double WINDOW_CLOSE_ICON_FAR_OFFSET = 33.0`|关闭图标远侧端点偏移。|
|`static constexpr double WINDOW_CLOSE_ICON_THICKNESS = 3.0`|关闭图标线宽。|
|`static constexpr double WINDOW_RESIZE_OUTER_OFFSET = 6.0`|缩放图标外侧偏移。|
|`static constexpr double WINDOW_RESIZE_LONG_INNER_OFFSET = 22.0`|缩放图标长线内侧偏移。|
|`static constexpr double WINDOW_RESIZE_SHORT_INNER_OFFSET = 14.0`|缩放图标短线内侧偏移。|
|`static constexpr double WINDOW_OUTLINE_INSET = 1.0`|窗口轮廓内缩距离。|
|`static constexpr double WINDOW_OUTLINE_THICKNESS = 2.0`|窗口轮廓线宽。|
|`static constexpr uint64_t POPUP_BOTTOM_MARGIN = 24u`|弹出菜单底部留白。|
|`static constexpr uint64_t POPUP_MAXIMUM_VISIBLE_ITEM_COUNT = 8u`|弹出菜单单次最多显示的项目行数。|
|`static constexpr double WINDOW_RESIZE_HIT_SIZE = 30.0`|窗口缩放入口命中区域尺寸。|
|`static uint32_t get_disabled_color(uint32_t color)`|返回降低透明度的禁用颜色。|

## 输入组件

### `easyvr/input/input_provider.h`

独立layout和IME应用的注册、输入、状态和排空接口。

#### `input_role_t`

声明：`enum class input_role_t`。

|枚举项|含义|
|---|---|
|`layout`|产生虚拟键盘按键的布局程序。|
|`ime`|处理按键、转发未使用事件并提交最终文字的输入法程序。|

#### `input_provider_state_t`

声明：`enum class input_provider_state_t`。

|枚举项|含义|
|---|---|
|`stopped`|当前未运行。|
|`starting`|已发起启动，等待注册。|
|`running`|已注册并处于运行状态。|

#### `provider_info_t`

声明：`struct provider_info_t`。

|声明|用途与调用语义|
|---|---|
|`uint64_t id = 0u`|对象或输入组件编号。|
|`std::u32string name`|组件显示名称，使用UTF-32。|
|`std::u32string language = U"en"`|IME语言代码，常用zh/en/ja；支持其它非空代码。layout沿用记录默认值，协议中的layout项省略language。|
|`input_role_t role = input_role_t::ime`|layout或IME角色。|
|`input_provider_state_t state = input_provider_state_t::stopped`|组件stopped、starting或running状态。|
|`bool configured = false`|是否来自引擎固定配置。|
|`bool active = false`|组件是否为查询会话相应角色当前选择的活动项；输入路径是否启用由input_ui_state_t::active表示。|
|`bool default_provider = false`|该IME是否为持久默认项。|
|`uint32_t process_id = 0u`|组件进程编号。|
|`std::string error`|组件最近的错误说明。|
|`bool operator==(const provider_info_t &other) const = default`|按对应成员值比较是否相等，返回bool。|

#### `input_ui_state_t`

声明：`struct input_ui_state_t`。

|声明|用途与调用语义|
|---|---|
|`bool active = false`|组件是否被当前选择，或输入区是否处于活动状态。|
|`bool physical = false`|当前是否为实体键盘模式。|
|`std::optional<render_rectangle_t> rectangle`|输入区在窗口中的逻辑矩形；没有关联输入区时为nullopt。|

#### `input_event_t`

声明：`struct input_event_t`。

|声明|用途与调用语义|
|---|---|
|`std::string event_type`|事件名称，例如key_down或key_up。|
|`std::u32string key`|逻辑按键名称。|
|`std::u32string text`|显示文字或IME提交文字，使用UTF-32。|
|`bool shift = false`|Shift是否按下。|
|`bool ctrl = false`|Ctrl是否按下。|
|`bool alt = false`|Alt是否按下。|
|`bool meta = false`|Windows/Meta是否按下。|
|`bool handled = false`|组件是否已消费当前按键；IME可将未消费按键继续转发。|
|`property_container data`|事件附加属性容器；具体字段取决于事件类型。|

#### `input_provider`

声明：`class input_provider`。

供独立layout/IME应用使用。注册后会话固定为组件角色，组件通过辅助表面呈现界面。IME处理按键并通过commit_text提交文字；layout发送虚拟按键。输入区状态由get_state和on_state_changed提供。异步任务必须成对begin_input_task/finish_input_task，排空包括这些任务和待发输出。

on_input的回调签名为void(input_provider &source, input_event_t &event)。process_input及on_input执行后，event.handled仍为false的按键会自动转发；消费按键时把handled设为true。若自行调用send_event转发同一按键，也应设置handled=true以避免重复。IME提交文字后通常消费对应按键。注册是异步过程，通过run或消息循环继续处理注册响应；同一线程只允许一个当前输入组件，注册后角色保持固定。

|声明|用途与调用语义|
|---|---|
|`event_signal<input_provider, input_ui_state_t> on_state_changed`|输入组件的活动输入区、模式或矩形状态变化时触发。|
|`event_signal<input_provider, input_event_t> on_input`|输入组件收到按键或文字事件时触发；可消费或转发。|
|`input_provider()`|构造本类型实例；参数含义见本类型说明及签名。|
|`virtual ~input_provider()`|析构对象，结束其资源或引用的生命周期。|
|`input_provider(const input_provider &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`input_provider &operator=(const input_provider &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`const input_ui_state_t &get_state() const`|读取输入界面状态。|
|`input_role_t get_role() const`|读取输入组件角色。|
|`bool get_draining() const`|读取组件是否正在排空输入。|
|`const std::vector<provider_info_t> &get_provider_list() const`|读取已知输入组件列表。|
|`void register_provider(input_role_t role = input_role_t::ime, bool default_provider = false, const std::u32string &name = U"", const std::u32string &language = U"en")`|注册当前独立程序为layout或IME；default_provider表示默认选择意向，name为显示名称。language仅用于IME，须为非空代码，省略时为en。一个会话角色固定且互斥。|
|`void begin_input_task()`|登记尚未完成的异步输入任务；用于延迟排空完成确认。|
|`void finish_input_task()`|完成一次begin_input_task登记；每个登记应对应一次完成。|
|`void send_event(const input_event_t &event)`|发送组件输出的按键事件；typed重载使用input_event_t，JSON重载使用事件对象。|
|`void send_event(json event)`|发送组件输出的按键事件；typed重载使用input_event_t，JSON重载使用事件对象。|
|`void commit_text(const std::u32string &text)`|作为IME提交最终文字，由引擎转发至当前输入窗口。|
|`void run()`|运行输入组件事件循环；未注册时先按默认IME角色发起注册，注册未成功或组件注销后返回。|
|`static bool dispatch_message(const json &message)`|尝试处理输入组件协议消息；属于组件接口的消息返回true。|

##### 派生扩展成员（protected）

以下成员供自定义派生类使用。受保护字段的直接修改应与所属类的变化通知规则配合；常规属性配置使用setter。

|声明|用途与调用语义|
|---|---|
|`virtual void process_state(input_ui_state_t &state)`|处理组件输入区状态，供派生类扩展。|
|`virtual void process_input(input_event_t &event)`|处理IME收到的按键；派生类可修改事件或设置handled，随后调用on_input事件链。|
|`virtual void process_drain()`|准备排空输入，派生实现需完成异步任务并停止旧路径输出。|

## 连接与运行时集成

### `easyvr/client/connection.h`

JSON请求、异步回调与事件分派连接。

#### `connection`

声明：`class connection`。

JSON请求连接，构造后尚未打开，可调用open或由send自动打开。request返回成功响应中的value；send的completion收到完整响应包，包括ok/error。event_callback接收服务事件。消息和回调通过pump在所属线程分派；跨线程投递使用post或get_dispatcher。连接不可复制。

|声明|用途与调用语义|
|---|---|
|`std::function<void(const json &)> event_callback`|连接收到服务事件后的回调，在pump分派时运行。|
|`connection()`|构造对象；参数、默认状态和约束见本类型说明。|
|`~connection()`|析构对象，结束其资源或引用的生命周期。|
|`connection(const connection &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`connection &operator=(const connection &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`void open()`|建立服务连接，完成发现、TLS和会话接入。|
|`void close()`|关闭连接，结束接收并清理待处理请求和回调。对象析构时自动关闭。|
|`bool get_connected() const`|读取连接是否处于已打开状态。|
|`json request(json message, std::chrono::milliseconds timeout = std::chrono::seconds(15))`|发送JSON请求并等待成功响应的value字段，默认超时15秒；服务失败抛出request_error，超时抛出engine_error。等待时会分派回调，需考虑重入。|
|`uint64_t send(json message, std::function<void(const json &)> completion = {})`|发送JSON请求并返回请求id；completion在所属线程收到完整响应对象，应用自行检查ok/value/error。|
|`void post(std::function<void()> callback)`|将callback加入连接所属线程的待执行回调。|
|`std::function<void(std::function<void()>)> get_dispatcher() const`|返回可用于投递回调的函数对象。由所属连接管理回调存活范围。|
|`void pump()`|分派当前可用的消息和回调；application版本同时更新并提交需要刷新的窗口。|
|`void wait_until(std::optional<std::chrono::steady_clock::time_point> deadline = std::nullopt)`|等待消息、回调或截止时间；deadline为nullopt时持续等待活动。|

### `easyvr/core/ui_runtime.h`

面向集成调用的运行时公开接口，以及射线命中和捕获记录。普通应用优先使用window、control和application接口。

#### `interaction_target_t`

声明：`enum class interaction_target_t`。

|枚举项|含义|
|---|---|
|`surface`|普通窗口表面。|
|`control`|具体控件。|
|`close_button`|窗口关闭按钮。|
|`tracking_button`|窗口跟踪模式菜单按钮。|
|`tracking_option`|窗口跟踪模式菜单项。|
|`move`|单手移动旋转操作。|
|`rotate`|双手控制环旋转操作。|
|`resize`|窗口逻辑尺寸调整。|

#### `ray_hit_t`

声明：`struct ray_hit_t`。

|声明|用途与调用语义|
|---|---|
|`uint64_t window = 0u`|关联窗口编号，0表示尚未关联。|
|`uint64_t control = 0u`|关联控件编号，0可表示窗口表面本身。|
|`double distance = 0.0`|射线起点到命中点或抓取参考的距离，单位米。|
|`double left = 0.0`|射线命中点在窗口内的逻辑横坐标。|
|`double top = 0.0`|射线命中点在窗口内的逻辑纵坐标。|
|`interaction_target_t target = interaction_target_t::surface`|交互目标类别。|
|`bool blocked = false`|命中目标是否受模态阻挡。|
|`optional<reference_object_type_t> tracking_mode`|跟踪切换菜单项对应模式，未命中时为nullopt。|
|`optional<size_t> rotation_handle`|旋转控制环块编号，未命中时为nullopt。|

#### `capture_state_t`

声明：`struct capture_state_t`。

|声明|用途与调用语义|
|---|---|
|`uint64_t window = 0u`|关联窗口编号，0表示尚未关联。|
|`uint64_t control = 0u`|关联控件编号，0可表示窗口表面本身。|
|`interaction_target_t target = interaction_target_t::surface`|交互目标类别。|
|`pose_t plane`|捕获开始时的表面参考位姿。|
|`pose_t grip`|捕获开始时的抓取相对位姿。|
|`vec3_t point`|捕获的局部交点。|
|`double physical_width = 0.0`|捕获开始时的窗口实际宽度，单位米。|
|`double distance = 0.0`|射线起点到命中点或抓取参考的距离，单位米。|
|`uint64_t text_anchor = 0u`|文本拖动选择的码点锚点。|
|`bool text_selection = false`|捕获是否用于文本选择。|
|`bool scrollbar_drag = false`|捕获是否用于滚动条拖动。|
|`bool backside = false`|是否从窗口背面开始捕获。|
|`optional<reference_object_type_t> tracking_mode`|跟踪切换菜单项对应模式，未命中时为nullopt。|
|`optional<size_t> rotation_handle`|旋转控制环块编号，未命中时为nullopt。|

#### `pointer_state_t`

声明：`struct pointer_state_t`。

|声明|用途与调用语义|
|---|---|
|`bool down = false`|当前扳机是否按下。|
|`bool release_required = false`|是否等待扳机先释放后再接受新的按下。|
|`bool grip_down = false`|当前侧握键是否按下。|
|`bool grip_release_required = false`|是否等待侧握键释放。|
|`vec3_t origin`|射线世界起点。|
|`vec3_t direction{0.0, 0.0, -1.0}`|射线世界方向。|
|`quat_t rotation`|四元数旋转；pointer_state_t表示手柄当前旋转。|
|`optional<ray_hit_t> hover`|当前射线命中记录，没有命中时为nullopt。|
|`optional<capture_state_t> capture`|当前捕获记录，没有捕获时为nullopt。|

#### `ui_runtime`

声明：`class ui_runtime`。

高级集成接口。get_current返回当前线程实例；控件构造和应用循环通常自动使用它。下列公开成员是实际头文件中可见的接口，直接写入状态容器须由集成调用方维护一致性，普通应用使用控件方法操作。签名中的reply等价于std::function<void(const json &)>，调用时可直接传入接收JSON响应的lambda。

|声明|用途与调用语义|
|---|---|
|`function<double(const u32string &, const font_t &)> measure`|文本宽度测量回调，返回逻辑宽度。|
|`function<uint64_t(const u32string &, const font_t &, double)> text_hit_test`|文本横坐标命中回调，返回UTF-32码点索引。|
|`function<optional<u32string>()> get_clipboard`|读取剪贴板Unicode文字的回调。|
|`function<bool(const u32string &)> set_clipboard`|设置剪贴板Unicode文字的回调，返回是否成功。|
|`unordered_map<uint64_t, shared_ptr<control_base>> object_map`|按编号索引控件对象的共享指针映射。|
|`vector<uint64_t> window_list`|运行时管理的窗口编号列表。|
|`unordered_map<u32string, optional<pose_t>> frame_map`|按参考名保存可选世界位姿。|
|`unordered_map<u32string, pointer_state_t> pointer_map`|按left/right保存手柄射线状态。|
|`uint64_t focus = 0u`|当前焦点控件编号，0表示无焦点。|
|`uint64_t active = 0u`|组件是否被当前选择，或输入区是否处于活动状态。|
|`bool stopped = false`|运行时是否已停止。|
|`pose_t world_origin`|当前世界参考原点位姿。|
|`ui_runtime()`|构造对象；参数、默认状态和约束见本类型说明。|
|`~ui_runtime()`|析构对象，结束其资源或引用的生命周期。|
|`static ui_runtime &get_current()`|取得当前线程的ui_runtime引用，由库管理生命周期。|
|`connection &get_connection()`|取得当前运行时的服务连接引用。|
|`void register_control(control_base &item)`|登记控件并分配运行时对象编号；控件构造时调用。|
|`void unregister_control(control_base &item)`|撤销控件登记；由控件销毁流程调用。|
|`void register_window(window &item)`|将窗口加入运行时窗口列表。|
|`void clear_reference_pose(window &item)`|清除指定窗口的参考姿态记录，使后续参考计算重新求值。|
|`void process_message(const json &message)`|处理一条服务JSON消息，更新输入、跟踪或窗口状态。|
|`void pump_message_list()`|分派连接中已到达的消息与回调。|
|`void wait_for_activity(optional<std::chrono::steady_clock::time_point> deadline = std::nullopt)`|等待服务输入、回调或deadline；nullopt表示等待下一次活动。|
|`void flush_window_list()`|提交需要更新的窗口元数据及绘图节点。|
|`bool get_has_window() const`|查询运行时是否仍有需要运行的窗口。|
|`void sync_input_ui()`|根据当前文本焦点同步输入界面的关联窗口与矩形。|
|`void show_input_ui(window &item, const rectangle_t &rectangle, reply completion = {})`|为item窗口的逻辑输入区rectangle唤起IME/layout；completion接收操作响应。|
|`void hide_input_ui(reply completion = {})`|收起当前输入区及关联IME/layout；completion在操作响应后执行。|
|`void prepare_provider_registration(reply completion)`|准备切换当前会话为输入组件，完成准备后调用completion。|
|`void complete_provider_registration(bool success)`|以success标记组件注册结果。|
|`bool get_component_session() const`|读取当前会话是否为输入组件。|
|`void send_request(json request)`|在连接有效时发送JSON请求。|
|`shared_ptr<dialog_future> show_dialog(window &item, window &owner)`|以owner为所属窗口显示item，返回模态结果对象。|
|`shared_ptr<window> get_window_by_id(uint64_t id) const`|按编号返回window共享指针；不存在时为空。|
|`shared_ptr<control> get_widget(uint64_t id) const`|按编号返回control共享指针；不存在时为空。|
|`shared_ptr<container_control> get_container(uint64_t id) const`|按编号返回container_control共享指针；不存在或类型不符时为空。|
|`void destroy(shared_ptr<control_base> item)`|释放指定对象及关联控件资源。|
|`void detach_control(control &item)`|从父容器移除控件。|
|`uint64_t get_id(const control_base &item) const`|查询指定对象的运行时编号。|
|`shared_ptr<window> get_owning_window(const control_base &item) const`|查询控件所在的顶层window共享指针。|
|`uint64_t get_parent(const control_base &item) const`|返回父对象编号；没有父级时为0。|
|`uint64_t get_revision(const control_base &item) const`|返回对象当前修改版本，供更新提交判断。|
|`bool is_disposed(const control_base &item) const`|判断对象是否已释放。|
|`bool is_internal(const window &item) const`|判断窗口是否为辅助输入表面。|
|`bool is_closed(const window &item) const`|判断窗口是否已关闭。|
|`bool is_loaded(const window &item) const`|判断窗口是否已加载。|
|`bool is_expanded(const combobox &item) const`|查询组合框弹出菜单状态。|
|`void set_internal(window &item, bool value)`|设置窗口辅助输入表面标记。|
|`void notify_changed(control_base &item)`|登记控件状态变化并请求更新所属窗口。|
|`bool emit_event(control_base &item, const u32string &name, event_container<event_data_t &> &handler_list, const json &data = json::object())`|先调用item.process_input，再按顺序调用handler_list。closing事件返回cancel，其他事件返回handled，缺失标记按false处理。|
|`void show(window &item)`|显示指定窗口。|
|`void finish_dialog(window &item, const json &result)`|以result完成指定窗口的模态结果。|
|`void insert(container_control &item, control &child, size_t index, const u32string &text = U"")`|向item容器的index处插入child，text作为集合显示文字。|
|`void add(container_control &item, control &child)`|向容器末尾添加child。|
|`void set_child_text(container_control &item, control &child, const u32string &text)`|修改子控件的集合显示文字。|
|`optional<pose_t> get_reference(const window &item) const`|返回窗口参考目标的世界位姿；不可跟踪时为nullopt。|
|`optional<pose_t> get_anchor(const window &item) const`|返回窗口局部position/rotation组合后的世界锚点位姿。|
|`optional<pose_t> get_world_pose(const window &item) const`|返回窗口表面中心的世界位姿；参考不可用时为nullopt。|
|`bool is_blocked(const window &item) const`|判断窗口是否受应用内模态窗口阻挡。|
|`bool is_interactable(const window &item) const`|综合可见性、启用状态、父级、页面和模态状态判断是否可交互。|
|`bool is_interactable(const control &item) const`|综合可见性、启用状态、父级、页面和模态状态判断是否可交互。|
|`bool is_eligible(const window &item, const u32string &hand) const`|判断hand激光是否允许与指定参考模式的窗口交互。|
|`rectangle_t get_absolute_rect(const control &item) const`|取得控件在顶层窗口中的绝对逻辑矩形。|
|`vector<control *> get_descendant_list(const window &item) const`|按控件树顺序返回窗口的全部后代控件。|
|`void activate(uint64_t id)`|激活id指定的窗口或控件所属窗口。|
|`void set_focus(uint64_t id)`|将键盘焦点切换到id指定的控件。|
|`void handle_key_up(const u32string &key, bool shift, bool ctrl, bool alt = false, bool meta = false)`|投递按键释放及修饰键状态。|
|`void replace_selection(control &item, const u32string &text)`|按用户编辑规则替换item当前文本选区。|
|`void input_text(const u32string &text)`|向当前文本焦点提交最终文本。|
|`void select(control &item, uint64_t start, uint64_t length)`|设置文本控件从start开始的length码点选区。|
|`rectangle_t get_popup_rectangle(const item_control &item) const`|取得项目控件的弹出菜单逻辑矩形。|
|`int64_t get_item_at(const item_control &item, double x, double y) const`|按窗口逻辑坐标x/y查找项目控件的行索引；未命中时为-1。|
|`void hide(window &item)`|隐藏指定窗口并取消关联输入和捕获。|
|`void close(shared_ptr<window> item, const json &result, const u32string &reason, bool force, reply respond = {})`|关闭item并传回result；reason描述关闭原因，force跳过取消判定，respond接收完成响应。|
|`void reparent(window &item, const reference_object_t &reference_object, bool keep_world)`|更换窗口空间参考，keep_world决定是否保留世界位姿。|
|`void cancel_window(uint64_t id, bool preserve_focus = false)`|取消窗口关联交互；preserve_focus指定是否保留焦点。|
|`void cancel_control(uint64_t id)`|取消控件相关悬停、捕获或编辑交互。|
|`void release(const u32string &hand, bool cancelled)`|释放指定hand的捕获，cancelled说明是否为取消释放。|
|`void activate_control(uint64_t id, const u32string &pointer, double left, double top)`|根据pointer和窗口逻辑坐标left/top激活控件的默认行为。|
|`void tick(double elapsed)`|推进插入点闪烁、摇杆滚动等时间相关交互；elapsed单位秒。|
|`void shutdown()`|停止运行时并释放会话与窗口资源。|
|`void remove(container_control &item, control &child)`|从item容器移除child。|
|`void clear(container_control &item)`|清空item容器。|
|`ray_hit_t get_target_at(const window &item, double left, double top) const`|根据窗口逻辑坐标计算交互目标记录。|
|`void handle_pointer_lost(const u32string &hand)`|处理指定手柄跟踪丢失并释放其交互。|
|`void handle_pointer_scroll(const u32string &hand, int32_t step_count)`|为手柄当前指向的滚动控件应用step_count个滚动步。|
|`void handle_key_input(const u32string &key, bool shift = false, bool ctrl = false, const u32string &text = U"", bool alt = false, bool meta = false)`|向当前窗口投递按键按下、修饰键与可选输入文本。|
|`uint64_t get_text_index(const control &item, double x, double y) const`|按控件局部逻辑坐标x/y计算文本码点索引。|
|`void update_pointer(const u32string &hand, vec3_t origin, vec3_t direction, bool down, quat_t rotation, const optional<ray_hit_t> &hit, bool grip_down = false)`|更新指定hand的射线、扳机down、四元数rotation、可选命中hit及侧握grip_down状态。|

## 文字与环境工具

### `easyvr/common/text_encoding.h`

Unicode、Base64、十六进制和占位文本格式转换。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`size_t get_base64_encoded_size(size_t byte_count)`|计算给定字节数的Base64编码长度；大小计算溢出时抛出异常。|
|`string encode_base64(std::span<const uint8_t> byte_buffer)`|将二进制字节编码为Base64文本。|
|`std::vector<uint8_t> decode_base64(std::string_view text)`|把Base64文本解码为字节数组；非法输入抛出异常。|
|`string convert_byte_buffer_to_hex(const uint8_t *data, size_t size)`|将size个字节转换为十六进制文本。|
|`u32string convert_str_to_u32str(const string &text)`|将严格UTF-8字符串转换为UTF-32字符串；非法编码抛出异常。|
|`string convert_u32str_to_str(const u32string &text)`|将Unicode标量序列编码为UTF-8；非法标量抛出异常。|
|`wstring convert_u32str_to_wstr(const u32string &text)`|将UTF-32转换为Windows宽字符串UTF-16。|
|`u32string convert_wstr_to_u32str(const wstring &text)`|将Windows宽字符串UTF-16转换为UTF-32。|
|`std::u32string format_text(const std::u32string &pattern, const std::vector<std::u32string> &argument_list)`|用argument_list替换pattern中的{0}、{1}等占位项，返回Unicode结果；无法匹配的内容按原文保留。|

### `easyvr/common/grapheme_map.h`

文本的扩展字素边界查询和UTF-16偏移映射。

#### `grapheme_map`

声明：`class grapheme_map`。

构造时按text建立字素边界。位置单位为UTF-32码点偏移，边界列表包括0和文本末尾；组合字符和Emoji序列可能占多个码点，但编辑移动可作为一个字素。

|声明|用途与调用语义|
|---|---|
|`explicit grapheme_map(const u32string &text)`|构造对象；参数、默认状态和约束见本类型说明。|
|`const vector<uint64_t> &get_boundary_list() const`|读取以UTF-32码点位置表示的字素边界列表。|
|`uint64_t get_first_boundary() const`|读取第一个字素边界。|
|`uint64_t get_last_boundary() const`|读取末尾字素边界。|
|`uint64_t get_floor_boundary(uint64_t position) const`|返回不大于position的最近字素边界。|
|`uint64_t get_ceiling_boundary(uint64_t position) const`|返回不小于position的最近字素边界。|
|`uint64_t get_previous_boundary(uint64_t position) const`|返回position之前的字素边界，到达开头时停在起始边界。|
|`uint64_t get_next_boundary(uint64_t position) const`|返回position之后的字素边界，到达末尾时停在末尾边界。|
|`uint64_t get_boundary_from_utf16(uint64_t position, bool trailing) const`|将UTF-16偏移映射为UTF-32字素边界；trailing选择后侧或前侧。|

### `easyvr/common/u32string_hash.h`

支持u32string_view查询的透明散列器。

#### `u32string_hash`

声明：`class u32string_hash`。

|声明|用途与调用语义|
|---|---|
|`using is_transparent = void`|透明散列标记，使哈希容器支持不同字符串视图类型查询。|
|`size_t operator()(u32string_view value) const noexcept`|计算Unicode字符串视图的size_t散列值，保证不抛出异常。|

### `easyvr/common/optional_type.h`

编译期optional类型判定。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`inline constexpr bool IS_OPTIONAL_TYPE = false`|template<typename value_type>的编译期判定；optional<T>为true，其他类型为false。|
|`inline constexpr bool IS_OPTIONAL_TYPE<optional<value_type>> = true`|template<typename value_type>的编译期判定；optional<T>为true，其他类型为false。|

### `driver/text/text_engine.h`

文本测量、文字命中和字素边界查询。

#### `text_engine`

声明：`class text_engine`。

全局命名空间的文本服务对象；measure和get_text_index接收UTF-32视图及系统字体描述。不可复制，生命周期由RAII管理。

|声明|用途与调用语义|
|---|---|
|`text_engine()`|构造本类型实例；参数含义见本类型说明及签名。|
|`text_engine(const text_engine &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`~text_engine()`|析构对象，结束其资源或引用的生命周期。|
|`text_engine &operator=(const text_engine &) = delete`|禁止复制或赋值；对象由其原始实例及生命周期管理。|
|`double measure(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic)`|测量Unicode文本在指定字体下的逻辑宽度。|
|`uint64_t get_text_index(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic, double x)`|将局部逻辑坐标映射为UTF-32码点位置，并按字素边界调整。|
|`std::vector<uint64_t> get_grapheme_boundary_list(std::u32string_view text)`|返回包含首尾位置的字素边界索引列表，索引单位为UTF-32码点。|

### `driver/process/application_environment.h`

应用参数、应用目录、资源目录和系统界面语言查询。

`easyvr::keyboard_modifier_t`定义在`easyvr/common/keyboard_key.h`，由`driver/process/application_environment.h`包含。该结构体保存`bool ctrl`、`shift`、`alt`、`meta`，默认均为false。`easyvr::get_keyboard_modifier()`读取本机Windows当前的修饰键状态并返回该结构体。该查询用于本地交互判断。`ui_runtime::read_local_keyboard_modifier`的类型为`function<keyboard_modifier_t()>`，可注入本地虚拟输入的修饰键回退查询；远程输入和实体输入采用已收到的修饰状态。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`easyvr::keyboard_modifier_t easyvr::get_keyboard_modifier()`|读取当前本机Ctrl、Shift、Alt与Windows键状态。|
|`std::string get_preferred_ui_language()`|优先返回EASYVR_LANGUAGE指定的语言，否则查询系统首选界面语言；查询失败时为en。|
|`std::vector<std::wstring> get_command_argument_list()`|返回当前进程启动参数，使用Windows宽字符串，省略可执行文件名。|
|`std::filesystem::path get_application_directory()`|返回当前应用可执行文件所在目录。|
|`std::filesystem::path get_framework_resource_directory()`|返回框架语言等资源所在目录。|
|`std::filesystem::path get_process_image_path()`|返回当前进程可执行文件的完整路径。|

### `driver/process/process_launcher.h`

本机进程启动接口。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`uint32_t launch_process(const std::filesystem::path &executable, const std::vector<std::u32string> &argument_list, const process_launch_option_t &option = {})`|在当前机器上创建隐藏控制台进程，返回新进程PID；option可指定工作目录与附加环境变量。失败抛出异常。|

#### `process_launch_option_t`

声明：`struct process_launch_option_t`。

|字段|用途|
|---|---|
|`working_directory`|新进程工作目录，为空时使用当前进程目录。|
|`environment_list`|以宽字符串键值对追加或覆盖的环境变量。|

## 错误与语言

### `easyvr/common/error_diagnostic.h`

源码位置、条件表达式和单行错误诊断。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`error_diagnostic get_error_diagnostic(const std::exception &error, const std::source_location &location = std::source_location::current())`|从异常取得已有诊断；异常没有诊断时使用调用位置构造。|
|`std::string get_error_message(const std::exception &error, const std::source_location &location = std::source_location::current())`|返回单行、带源码位置的异常诊断文字。|

#### `error_diagnostic`

声明：`class error_diagnostic`。

诊断值记录文件、行列、函数和条件；source_location默认捕获接口调用位置。get_message输出单行VSCode可识别诊断格式。

|声明|用途与调用语义|
|---|---|
|`explicit error_diagnostic(const std::source_location &location = std::source_location::current(), std::string_view condition = {})`|构造本类型实例；参数含义见本类型说明及签名。|
|`error_diagnostic(std::string file, uint64_t line, uint64_t column, std::string function, std::string condition)`|构造本类型实例；参数含义见本类型说明及签名。|
|`virtual ~error_diagnostic()`|析构对象，结束其资源或引用的生命周期。|
|`const std::string &get_file() const`|读取诊断源文件名。|
|`uint64_t get_line() const`|读取诊断行号。|
|`uint64_t get_column() const`|读取诊断列号。|
|`const std::string &get_function() const`|读取诊断函数名。|
|`const std::string &get_condition() const`|读取失败的条件表达式。|
|`std::string get_message(std::string_view key = {}, std::string_view detail = {}) const`|返回file:line:column: error: condition [key] detail格式的单行文字。|

### `easyvr/common/error.h`

控件与绘图错误键、结构化异常和断言式条件检查。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`string_view get_language_key(error_key_t key)`|将错误枚举转换为语言键；request_error和localized_exception成员版本返回异常自身的键。|
|`[[noreturn]] void fail(error_key_t key, const source_location &location = source_location::current(), string_view condition = {})`|按错误键、可选格式化参数和调用位置抛出engine_error；不返回。|
|`void require_condition(bool condition, string_view expression, error_key_t key = error_key_t::unknown, const source_location &location = source_location::current())`|condition为false时按expression、错误键和参数抛出engine_error。|
|`[[noreturn]] void fail(error_key_t key, string argument, const source_location &location = source_location::current(), string_view condition = {})`|按错误键、可选格式化参数和调用位置抛出engine_error；不返回。|
|`void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location = source_location::current())`|condition为false时按expression、错误键和参数抛出engine_error。|
|`[[noreturn]] void fail(error_key_t key, vector<string> argument_list, const source_location &location = source_location::current(), string_view condition = {})`|按错误键、可选格式化参数和调用位置抛出engine_error；不返回。|
|`void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location = source_location::current())`|condition为false时按expression、错误键和参数抛出engine_error。|

#### `error_key_t`

声明：`enum class error_key_t`。

|枚举项|含义|
|---|---|
|`unknown`|未分类错误。|
|`owning_thread_required`|必须在对象所属线程调用。|
|`callable_required`|必须提供可调用函数。|
|`candidate_string_sequence`|候选项必须为字符串序列。|
|`candidate_index_invalid`|候选索引无效。|
|`operation_failed`|操作失败。|
|`service_disconnected`|服务连接已断开。|
|`service_request_timeout`|服务请求超时。|
|`number_required`|要求数值。|
|`finite_number_required`|要求有限数值。|
|`unsigned_integer_required`|要求无符号整数。|
|`three_component_required`|要求三个数值分量。|
|`name_invalid`|名称为空或包含U+0000。|
|`duplicate_property`|属性键重复。|
|`unknown_property`|属性键不存在。|
|`property_type_mismatch`|属性类型不匹配。|
|`duplicate_control_name`|控件容器中名称重复。|
|`duplicate_tabpage_name`|页面容器中名称重复。|
|`event_data_object_required`|事件数据必须为对象。|
|`object_disposed`|对象已释放。|
|`window_activation_failed`|窗口激活失败。|
|`control_focus_failed`|控件聚焦失败。|
|`client_mismatch`|对象所属运行时不匹配。|
|`control_has_parent`|控件已有父级。|
|`cyclic_control_hierarchy`|控件父子关系成环。|
|`cyclic_reference_object`|窗口参考关系成环。|
|`control_not_in_container`|指定控件不在容器内。|
|`child_text_unsupported`|该容器不支持子项显示文字。|
|`item_not_in_collection`|指定项目不在集合内。|
|`item_index_out_of_range`|项目位置越界。|
|`selected_item_index_out_of_range`|项目选择索引越界。|
|`selected_tab_index_out_of_range`|页签选择索引越界。|
|`positive_rect_required`|矩形宽高必须为正。|
|`positive_row_height_required`|行高必须为正。|
|`positive_tab_size_required`|页签厚度必须为正。|
|`font_family_invalid`|字体家族无效。|
|`font_size_invalid`|字号无效。|
|`title_font_family_invalid`|窗口标题字体家族无效。|
|`title_font_size_invalid`|窗口标题字号无效。|
|`tab_font_family_invalid`|页签字体家族无效。|
|`tab_font_size_invalid`|页签字号无效。|
|`physical_scale_invalid`|物理缩放倍数无效。|
|`position_invalid`|位置无效。|
|`rotation_invalid`|欧拉旋转无效。|
|`combobox_item_required`|只读组合框文字必须匹配列表项目。|
|`invalid_dialog_owner`|模态所属窗口或显示状态无效。|
|`invalid_reference_object_type`|参考目标类型无效。|
|`reference_not_tracked`|空间参考当前不可跟踪。|
|`unknown_reference_object`|参考目标不存在。|
|`invalid_reference_owner`|参考窗口无效。|
|`control_required`|要求非空控件。|
|`tabpage_required`|要求非空页面。|
|`invalid_rotation`|四元数旋转无效。|
|`zero_direction`|向量不能规范化为有效方向。|
|`invalid_utf8_leading_byte`|UTF-8首字节无效。|
|`invalid_utf8_continuation_byte`|UTF-8续字节无效。|
|`truncated_utf8`|UTF-8序列截断。|
|`overlong_utf8`|UTF-8采用过长编码。|
|`invalid_utf8_scalar`|UTF-8包含非法Unicode标量。|
|`invalid_utf32_scalar`|UTF-32包含非法Unicode标量。|
|`truncated_utf16_surrogate`|UTF-16代理对截断。|
|`invalid_utf16_surrogate`|UTF-16代理项无效。|
|`invalid_utf16_low_surrogate`|UTF-16低代理项无效。|
|`event_handler_null`|事件处理函数为空。|
|`window_render_failed`|窗口绘制失败。|
|`service_stopped`|运行时服务已停止。|
|`window_closing`|窗口正在关闭。|
|`window_closed`|窗口已关闭。|
|`invalid_drawing_coordinate`|绘图坐标无效。|
|`invalid_drawing_radius`|绘图半径无效。|
|`invalid_drawing_thickness`|绘图线宽无效。|
|`invalid_drawing_opacity`|绘图透明度无效。|
|`invalid_drawing_rectangle`|绘图矩形无效。|
|`invalid_drawing_image`|绘图图像参数无效。|
|`drawing_image_size_overflow`|图像字节大小计算溢出。|
|`invalid_drawing_path`|路径或裁剪层级无效。|
|`invalid_input_provider_role`|输入组件角色无效。|
|`language_pack_unavailable`|语言文件不可用。|
|`language_pack_object_required`|语言文件根值必须为对象。|
|`language_value_text_required`|语言条目必须为文字。|
|`language_key_unavailable`|语言键不可用。|
|`invalid_base64`|Base64文本无效。|
|`base64_size_overflow`|Base64大小计算溢出。|
|`count`|枚举计数哨兵，调用时使用具体错误键。|

#### `engine_error`

声明：`class engine_error : public error_diagnostic, public runtime_error`。

控件与绘图异常，同时继承error_diagnostic和std::runtime_error；get_key返回error_key_t，what()返回单行诊断。

|声明|用途与调用语义|
|---|---|
|`engine_error(error_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current(), string_view condition = {})`|按key生成异常，argument_list代入本地化说明；location默认捕获调用位置，condition保存失败条件。|
|`error_key_t get_key() const`|读取结构化错误键。|
|`const vector<string> &get_argument_list() const`|读取错误格式化参数。|

宏`REQUIRE(condition, ...)`捕获条件文本并调用require_condition；可传error_key_t及格式化参数，条件表达式只求值一次。

### `easyvr/localization/error.h`

连接层错误键及本地化异常。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`string_view get_language_key(language_key_t key)`|将错误枚举转换为语言键；request_error和localized_exception成员版本返回异常自身的键。|
|`string get_localized_error(language_key_t key, const vector<string> &argument_list = {})`|按language_key_t和argument_list生成本地化错误文字。|
|`void select_error_language(const string &language)`|选择连接错误语言。|
|`string get_error_language()`|返回当前连接错误语言代码。|
|`using localized_invalid_argument = localized_exception<invalid_argument>`|localized_exception<invalid_argument>别名。|
|`using localized_runtime_error = localized_exception<runtime_error>`|localized_exception<runtime_error>别名。|
|`void require_transport_condition(bool condition, string_view expression, language_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current())`|condition为false时抛出连接层本地化异常，保留expression和源码位置。|

#### `language_key_t`

声明：`enum class language_key_t`。

|枚举项|含义|
|---|---|
|`unknown`|未分类错误。|
|`service_disconnected`|服务连接已断开。|
|`operation_failed`|操作失败。|
|`invalid_utf32_scalar`|UTF-32包含非法Unicode标量。|
|`winsock_initialization_failed`|网络运行环境初始化失败。|
|`service_connection_failed`|连接服务失败。|
|`invalid_frame_length`|接收帧长度无效。|
|`json_object_required`|消息必须为JSON对象。|
|`invalid_outgoing_frame_size`|发送帧大小无效。|
|`socket_wait_failed`|套接字等待失败。|
|`accepted_connection_configuration_failed`|连接配置失败。|
|`service_connection_cancelled`|连接操作已取消。|
|`service_identity_mismatch`|服务身份或启动参数不匹配。|
|`tls_operation_failed`|TLS操作失败。|
|`authentication_failed`|接入鉴权失败。|
|`invalid_session`|会话无效。|
|`heartbeat_timeout`|心跳超时。|
|`remote_service_unavailable`|远程服务不可用。|
|`service_startup_timeout`|服务启动超时。|
|`executable_location_failed`|可执行文件位置查询失败。|
|`native_service_required`|需要原生服务程序。|
|`native_service_start_failed`|原生服务启动失败。|
|`count`|枚举计数哨兵，调用时使用具体错误键。|

#### `localized_exception<base_type>`

声明：`class localized_exception : public error_diagnostic, public base_type`。

模板异常，同时继承error_diagnostic和base_type。localized_invalid_argument与localized_runtime_error分别对应invalid_argument和runtime_error。get_language_key()成员返回language_key_t枚举。

|声明|用途与调用语义|
|---|---|
|`localized_exception(language_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current(), string_view expression = {})`|按连接错误key和argument_list生成本地化异常，location记录调用位置，expression保存失败条件。|
|`language_key_t get_language_key() const`|将错误枚举转换为语言键；request_error和localized_exception成员版本返回异常自身的键。|
|`const vector<string> &get_argument_list() const`|读取错误格式化参数。|

宏`REQUIRE_TRANSPORT(condition, ...)`捕获条件文本并调用require_transport_condition；参数包含language_key_t和可选参数列表。普通异常读取说明使用继承的what()。

### `easyvr/localization/request_error.h`

远端请求失败的异常类型。

#### `request_error`

声明：`class request_error : public error_diagnostic, public std::runtime_error`。

请求失败异常，同时提供std::runtime_error::what()和error_diagnostic的源位置接口；language_key与argument_list保留服务给出的错误信息。

|声明|用途与调用语义|
|---|---|
|`request_error(std::string language_key, std::string message, std::vector<std::string> argument_list, error_diagnostic diagnostic)`|由UTF-8语言键、服务错误说明、格式化参数及已有源码诊断构造请求异常。|
|`const std::string &get_language_key() const`|将错误枚举转换为语言键；request_error和localized_exception成员版本返回异常自身的键。|
|`const std::vector<std::string> &get_argument_list() const`|读取错误格式化参数。|

### `easyvr/localization/language_pack.h`

界面语言选择和语言文本查询。

#### `language_pack`

声明：`class language_pack`。

单例语言包，通过get_current取得引用。支持zh、ja、en，默认根据系统语言选择；界面重绘时使用当前选择。

|声明|用途与调用语义|
|---|---|
|`static language_pack &get_current()`|返回当前语言包单例引用，调用方无需创建或销毁。|
|`void select_language(const std::u32string &language)`|选择界面语言，支持zh、ja、en及其地区形式归一化。|
|`std::string get_code() const`|读取当前语言代码。|
|`std::u32string get_text(const std::u32string &key) const`|按Unicode语言键返回翻译文字；键不存在时返回键本身。|
|`std::string get_message(const std::string &key, const std::vector<std::string> &argument_list) const`|读取UTF-8语言键，按{0}、{1}等占位项代入UTF-8参数，返回UTF-8说明。|

## 编码与协议配套

### `easyvr/common/drawing_validation.h`

绘图参数的独立合法性检查。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`void validate_drawing_coordinate_list(std::span<const double> value_list)`|检查坐标列表中的值均为有限数。|
|`void validate_drawing_radius_pair(double radius_x, double radius_y)`|检查椭圆或圆角半径为有限且非负。|
|`void validate_drawing_thickness(double thickness)`|检查线宽为有限正数。|
|`void validate_drawing_opacity(double opacity)`|检查透明度为有限数且位于0至1。|
|`void validate_drawing_rectangle(double left, double top, double width, double height)`|检查坐标有限、宽高非负，并检查边界计算。|
|`void validate_drawing_image(uint64_t width, uint64_t height, size_t pixel_byte_count)`|检查像素宽高、RGBA字节数与大小计算范围。|

### `easyvr/serialization/property_encode.h`

属性与事件配套值的JSON编码和解码接口。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`std::string encode_wire_property_name(std::u32string_view name)`|将UTF-32属性名称转换为传输字段名称。|
|`std::u32string decode_wire_property_name(std::string_view name)`|将传输字段名称转换为UTF-32属性名称。|
|`json encode_property_value(const property_value &value)`|将property_value中的已支持值转换为JSON。|
|`json encode_property_container(const property_container &property_table)`|将全部属性转换为JSON对象。|
|`json encode_vec3(const vec3_t &value)`|将三维向量转换为JSON坐标值。|
|`property_container decode_event_property_container(const json &value)`|将JSON事件字段解码为属性容器，供event_data_t使用。|
|`std::vector<provider_info_t> decode_input_provider_list(const json &value)`|从JSON解析provider_info_t列表。|
|`vec3_t decode_vec3(const json &value, const u32string &key)`|从value中按key读取并检查三维向量。|

### `easyvr/serialization/error_encode.h`

结构化错误诊断的JSON转换。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`nlohmann::json encode_error_diagnostic(const error_diagnostic &diagnostic)`|将源码文件、行列、函数和条件转换为JSON诊断对象。|
|`error_diagnostic decode_error_diagnostic(const nlohmann::json &value, const std::source_location &location = std::source_location::current())`|从JSON还原诊断对象；缺失信息使用指定调用位置。|
|`nlohmann::json encode_error_payload(const std::exception &error, const std::source_location &location = std::source_location::current())`|将异常转换为包含语言键、参数、说明和诊断的JSON错误对象。|

### `easyvr/common/keyboard_key.h`

特殊按键枚举及文本键名解析。`keyboard_key_t`包含`unknown`、`backquote`、`backspace`、`tab`、`enter`、`escape`、`space`、方向键`left/right/up/down`、`home/end/page_up/page_down/insert/delete_key`、`caps_lock/num_lock/scroll_lock/menu/pause`、`f1`至`f24`，以及`control/shift/alt/meta`各自的通用、左侧和右侧枚举项，例如`control/left_control/right_control`。

|声明|用途与返回值|
|---|---|
|`keyboard_key_t parse_keyboard_key(std::string_view text)`|解析UTF-8特殊键名，未识别时返回unknown。|
|`keyboard_key_t parse_keyboard_key(std::u32string_view text)`|解析UTF-32特殊键名，未识别时返回unknown。|

键名按大小写匹配，支持`Ctrl/Control`、`Enter/Return`、`Meta/Win`及相应左右修饰键别名。普通字符通过事件的key/text读取；unknown仅表示未匹配特殊键。

### `easyvr/serialization/protocol_key.h`

JSON字段、操作和事件名称枚举及字符串转换。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`std::string_view get_request_key(request_key_t value)`|将request_key_t转换为JSON请求字段名。|
|`std::string_view get_response_key(response_key_t value)`|将response_key_t转换为JSON响应字段名。|
|`std::string_view get_common_key(common_key_t value)`|将common_key_t转换为JSON公共字段名。|
|`std::string_view get_operation_key(operation_key_t value)`|将operation_key_t转换为JSON操作名称。|
|`std::string_view get_message_type_key(message_type_key_t value)`|将message_type_key_t转换为消息类型名称。|
|`std::string_view get_event_type_key(event_type_key_t value)`|将event_type_key_t转换为事件类型名称。|
|`std::string_view get_provider_role_key(provider_role_key_t value)`|将provider_role_key_t转换为输入组件角色名称。|
|`std::string_view get_reference_type_key(reference_type_key_t value)`|将reference_type_key_t转换为参考目标名称。|
|`std::string_view get_setting_key(setting_key_t value)`|将setting_key_t转换为设置字段名称。|
|`std::optional<operation_key_t> parse_operation_key(std::string_view value)`|将协议操作名称解析为枚举。|
|`std::optional<message_type_key_t> parse_message_type_key(std::string_view value)`|将消息类型名称解析为枚举。|
|`std::optional<event_type_key_t> parse_event_type_key(std::string_view value)`|将事件类型名称解析为枚举。|
|`std::optional<provider_role_key_t> parse_provider_role_key(std::string_view value)`|将layout/ime角色名称解析为枚举。|
|`std::optional<reference_type_key_t> parse_reference_type_key(std::string_view value)`|将参考对象名称解析为枚举。|

这五个parse函数精确匹配完整名称，区分大小写；未知名称、额外空白或多余字符返回std::nullopt。解析成功后可直接比较枚举，发送协议消息时用对应get函数取得字符串。

#### `request_key_t`

声明：`enum class request_key_t`。

|枚举项|含义|
|---|---|
|`client_nonce`|客户端鉴权随机数字段。|
|`command_list`|绘图命令数组字段。|
|`default_provider`|默认组件选择标记字段。|
|`event`|待转发的事件对象字段。|
|`metadata`|窗口元数据字段。|
|`node`|绘图节点编号字段。|
|`node_list`|绘图节点列表字段。|
|`op`|请求操作名称字段。|
|`order`|窗口绘图节点顺序字段。|
|`proof`|鉴权证明字段。|
|`role`|组件角色字段。|
|`window_list`|窗口列表字段。|

#### `response_key_t`

声明：`enum class response_key_t`。

|枚举项|含义|
|---|---|
|`access_credential`|接入凭据字段。|
|`error`|错误负载或说明字段。|
|`ok`|请求成功标记字段。|
|`port`|服务端口字段。|
|`public_key_fingerprint`|服务公钥指纹字段。|
|`value`|响应结果值字段。|
|`window_count`|窗口数量字段。|

#### `common_key_t`

声明：`enum class common_key_t`。

|枚举项|含义|
|---|---|
|`active`|输入组件活动标记字段。|
|`alt`|Alt修饰键字段。|
|`argument_list`|错误格式化参数字段。|
|`auxiliary`|辅助表面标记字段。|
|`ctrl`|Ctrl修饰键字段。|
|`direction`|射线方向字段。|
|`trigger`|扳机按下状态字段。|
|`grip`|侧握按下状态字段。|
|`joystick`|摇杆状态对象字段。|
|`x`|X分量字段。|
|`y`|Y分量字段。|
|`pressed`|摇杆按下状态字段。|
|`primary`|X/A面键状态字段。|
|`secondary`|Y/B面键状态字段。|
|`enabled`|窗口交互启用状态字段。|
|`frame_map`|参考坐标系姿态表字段。|
|`hand`|left/right手柄名字段。|
|`height`|逻辑高度字段。|
|`id`|请求或对象编号字段。|
|`ipc_service_port`|IPC接入端口字段。|
|`key`|逻辑按键名字段。|
|`language_key`|错误语言键字段。|
|`left`|逻辑横坐标字段。|
|`lost`|跟踪丢失标记字段。|
|`message`|错误说明字段。|
|`message_type`|消息类型字段。|
|`event_type`|事件类型字段。|
|`rectangle`|输入区矩形字段。|
|`meta`|Windows/Meta修饰键字段。|
|`name`|应用窗口或组件名称字段。|
|`origin`|射线起点字段。|
|`owner_created`|所属进程创建时间字段。|
|`owner_process_id`|所属进程编号字段。|
|`physical`|实体键盘模式标记字段。|
|`physical_scale`|窗口缩放倍数字段。|
|`position`|空间位置字段。|
|`process_id`|进程编号字段。|
|`reference`|参考目标字段。|
|`reference_map`|窗口参考姿态表字段。|
|`reference_window`|参考窗口编号字段。|
|`rotation`|空间旋转字段。|
|`server_nonce`|服务端鉴权随机数字段。|
|`session_id`|会话编号字段。|
|`session_token`|会话凭据字段。|
|`shift`|Shift修饰键字段。|
|`text`|文字内容字段。|
|`top`|逻辑纵坐标字段。|
|`version`|协议版本字段。|
|`visible`|窗口可见标记字段。|
|`width`|逻辑宽度字段。|
|`window`|窗口编号字段。|
|`world_origin`|世界参考原点字段。|
|`world_position`|窗口世界位置字段。|
|`world_rotation`|窗口世界旋转字段。|
|`column`|诊断列号字段。|
|`condition`|失败条件字段。|
|`diagnostic`|源码诊断对象字段。|
|`file`|诊断源文件字段。|
|`function`|诊断函数字段。|
|`line`|诊断行号字段。|
|`provider_list`|输入组件列表字段。|
|`state`|组件运行状态字段。|
|`configured`|固定配置标记字段。|
|`executable`|组件可执行文件字段。|
|`provider_id`|输入组件编号字段。|
|`language`|IME语言代码字段。|
|`desktop`|引擎配置中的Desktop应用字段。|

#### `operation_key_t`

声明：`enum class operation_key_t`。

|枚举项|含义|
|---|---|
|`body_reset`|重置Body跟踪中心名称。|
|`clipboard_get`|读取剪贴板名称。|
|`clipboard_set`|写入剪贴板名称。|
|`show_input_ui`|唤起输入界面名称。|
|`hide_input_ui`|收起输入界面名称。|
|`input_provider_drained`|组件排空完成确认名称。|
|`input_provider_register`|注册输入组件名称。|
|`input_provider_send`|输入组件发送事件名称。|
|`ping`|连接探测名称。|
|`pointer_capture`|捕获指定手柄激光名称。|
|`pointer_release`|释放指定手柄捕获名称。|
|`present`|提交窗口与绘图节点名称。|
|`settings_get`|读取引擎设置名称。|
|`settings_set`|修改引擎设置名称。|
|`surface_close`|关闭窗口表面名称。|
|`input_provider_list`|查询输入组件名称。|
|`input_provider_start`|启动输入组件名称。|
|`input_provider_select`|切换输入组件名称。|

#### `message_type_key_t`

声明：`enum class message_type_key_t`。

|枚举项|含义|
|---|---|
|`authenticate`|鉴权证明消息名称。|
|`challenge`|服务端鉴权挑战名称。|
|`client_hello`|客户端接入请求名称。|
|`heartbeat`|会话心跳名称。|
|`event`|待转发的事件对象名称。|
|`request`|请求消息名称。|
|`response`|响应消息名称。|
|`welcome`|会话接入结果名称。|

#### `event_type_key_t`

声明：`enum class event_type_key_t`。

|枚举项|含义|
|---|---|
|`focus_in`|窗口获得选择名称。|
|`focus_out`|窗口失去选择名称。|
|`key_down`|按键按下名称。|
|`key_up`|按键释放名称。|
|`ime_submit`|IME最终文字提交名称。|
|`input_drain`|输入组件排空请求名称。|
|`input_ui_state`|输入区状态同步名称。|
|`pointer`|手柄激光输入名称。|
|`tracking`|参考目标跟踪同步名称。|
|`render_error`|窗口绘图失败名称。|

#### `provider_role_key_t`

声明：`enum class provider_role_key_t`。

|枚举项|含义|
|---|---|
|`ime`|输入法角色名称。|
|`layout`|虚拟键盘布局角色名称。|

#### `reference_type_key_t`

声明：`enum class reference_type_key_t`。

|枚举项|含义|
|---|---|
|`body`|Body身体位置参考名称。|
|`head`|头显参考名称。|
|`input_ui`|输入界面参考名称。|
|`left`|左手柄参考名称。|
|`right`|右手柄参考名称。|
|`window`|窗口编号名称。|
|`world`|世界参考名称。|

#### `setting_key_t`

声明：`enum class setting_key_t`。

|枚举项|含义|
|---|---|
|`laser_position_offset`|激光起点偏移字段。|
|`laser_rotation_offset`|激光旋转偏移字段。|

## C调用约定与链接宏

### `engine_interface.h`

基于不透明句柄的C调用约定接口，供语言绑定或底层连接调用。

#### 自由函数与类型别名

|声明|用途与返回值|
|---|---|
|`int32_t engine_interface_open(void **client) noexcept`|创建并连接客户端，成功将不透明句柄写入*client；返回0成功、-1失败。|
|`int32_t engine_interface_get_identity(void *client, engine_interface_buffer_t *result) noexcept`|把当前会话身份JSON的UTF-8字节写入result，返回0或-1。|
|`int32_t engine_interface_receive(void *client, engine_interface_buffer_t *result) noexcept`|等待一条接收消息，成功将UTF-8 JSON字节写入result；返回0成功、1连接关闭、-1失败。|
|`int32_t engine_interface_send(void *client, const uint8_t *data, size_t size) noexcept`|发送data指向的size个UTF-8 JSON字节；data非空且size大于0，返回0或-1。|
|`int32_t engine_interface_measure_text(const char32_t *text, size_t count, const engine_interface_font_t *font, double *width) noexcept`|按font测量count个UTF-32码点，把宽度写入width；返回0或-1。|
|`int32_t engine_interface_get_text_index(const char32_t *text, size_t count, const engine_interface_font_t *font, double x, uint64_t *index) noexcept`|将逻辑横坐标x映射为码点索引并写入index；返回0或-1。|
|`int32_t engine_interface_get_grapheme_boundary_list(const char32_t *text, size_t count, engine_interface_buffer_t *result) noexcept`|把uint64_t码点边界序列的原生字节写入result；size以字节计，返回0或-1。结果通过release_buffer释放。|
|`void engine_interface_shutdown(void *client) noexcept`|停止句柄关联通信并解除接收等待，保留句柄供close释放。|
|`void engine_interface_close(void *client) noexcept`|释放客户端句柄；nullptr可安全传入，释放后禁止继续使用。|
|`void engine_interface_release_buffer(engine_interface_buffer_t *buffer) noexcept`|释放库返回的buffer.data并把字段清零；buffer本身由调用方管理。|
|`const char *engine_interface_get_last_error() noexcept`|返回当前线程最后记录的UTF-8 JSON错误文本指针；由库管理，需保留时立即复制。|

#### `engine_interface_buffer_t`

声明：`struct engine_interface_buffer_t`。

|声明|用途与调用语义|
|---|---|
|`uint8_t *data = nullptr`|库分配的字节指针；使用engine_interface_release_buffer释放。|
|`size_t size = 0u`|data的有效字节数，不包含文本结尾符。|

#### `engine_interface_font_t`

声明：`struct engine_interface_font_t`。

|声明|用途与调用语义|
|---|---|
|`const char32_t *family = nullptr`|字体家族UTF-32数组指针，长度由family_size给出。|
|`size_t family_size = 0u`|family指向的UTF-32码点数。|
|`uint64_t size = 0u`|逻辑字号；传给文本接口前设为正数。|
|`bool bold = false`|是否加粗。|
|`bool italic = false`|是否斜体。|

这些函数使用extern "C"链接名，头文件本身使用C++类型声明。所有int32_t状态接口以0表示成功、-1表示失败，receive额外以1表示连接关闭。失败后立即在同一线程读取get_last_error。返回缓冲区使用release_buffer释放，输入字符串按显式长度读取，无需结尾符。调用者保证输入指针与输出指针有效；text在count=0时可为nullptr。句柄close后停止使用。

### `engine_interface_api.h`

静态库与DLL接口导出宏。调用方按链接形式定义宏，业务代码通常无需直接操作。

|宏或编译定义|用途|
|---|---|
|`ENGINE_INTERFACE_BUILD`|构建DLL时使ENGINE_INTERFACE_API展开为__declspec(dllexport)|
|`ENGINE_INTERFACE_STATIC`|静态库和其调用方使用，ENGINE_INTERFACE_API展开为空|
|`ENGINE_INTERFACE_API`|未定义前述构建宏时展开为__declspec(dllimport)，声明DLL导入接口|

## 常见调用组合

|场景|调用入口|
|---|---|
|创建普通窗口|构造window→配置属性→get_control_list().add→show→easyvr::run|
|配置字体|复制get_font()返回的font_t→修改字段→set_font|
|从后台更新界面|begin_invoke(callback)→在callback中调用setter|
|打开模态窗口|构造独立window→show_dialog(owner)→通过dialog_future等待或查询→窗口close(result)|
|自定义控件|派生control或text_control→重载render/render_overlay→状态改变后invalidate|
|创建页签|构造tabcontrol与tabpage→tabpage_list.add(page,text)→向page添加子控件|
|修改文本选区|set_selection(anchor,active)或select(start,length)→get_selected_text/replace_selection|
|移除事件回调|保存on_click.add(callback)返回的token→on_click.remove(token)|
|自定义IME|register_provider(input_role_t::ime)→run分派on_input→消费并commit_text，或保持handled=false自动转发|
|自定义layout|input_provider.register_provider(input_role_t::layout)→根据state显示辅助窗口→send_event发送按键→run|
|手动集成应用循环|周期调用easyvr::pump；宿主负责安排调用时机与其他工作|

示例应用目录为`repo/app/demo/cpp`；应用负责把API头文件和已编译的engine_interface库组合为可执行程序。Python示例位于`repo/app/demo/python`。

## 标准对话框

对话框在VR窗口中显示。各实例的构造函数只接收`const std::u32string &name`，名称在实例存活期间固定。调用`show_dialog(window &owner)`返回`shared_ptr<dialog_future>`；继续运行应用事件循环，通过`on_closed`读取结果。应用持有对话框引用直到关闭。模态对话框禁用直接父窗口，同一会话的其它窗口可继续操作。对话框继承父窗口的`physical_scale`，在World中置于现有窗口前方，并可独立拖动。

### `easyvr/dialog/dialog_window.h`

`dialog_window : window`是标准对话框的基类，构造函数供派生类使用。`shared_ptr<dialog_future> show_dialog(window &owner_window)`显示模态窗口。通用窗口的标题、位置、事件和`get_dialog_result()`仍可使用。

### `easyvr/dialog/color_dialog.h`

`color_dialog : dialog_window`提供二维饱和度／亮度色域、独立色相条和透明度条、RGB与HSB／HSV数值模式、新旧颜色预览及默认值按钮。激光按住色域或通道条时连续选色。所有颜色参数采用32位无符号整数`0xRRGGBBAA`，每个RGBA通道范围0～255；色相范围0～360°，饱和度和亮度范围0～100%。RGB与HSB切换保留当前颜色与alpha。

|接口|用途|
|---|---|
|`explicit color_dialog(const u32string &name)`|创建颜色选择对话框|
|`uint32_t get_color() const`|读取当前选择的颜色|
|`void set_color(uint32_t value)`|设置初始颜色，也可在显示期间同步颜色|
|`uint32_t get_default_color() const`|读取默认值按钮使用的颜色，初始为不透明白色|
|`void set_default_color(uint32_t value)`|设置该属性对应的默认颜色，保持当前待选颜色不变|
|`bool get_accepted() const`|确定返回true；取消或关闭返回false|
|`shared_ptr<dialog_future> show_dialog(window &owner_window)`|保存打开时的颜色并显示对话框|

确定时保留颜色，窗口结果为`"ok"`；取消时恢复打开时的颜色，结果为`"cancel"`。`on_closed`回调中可读取`get_accepted()`和`get_color()`。默认值按钮仅将待选颜色调整到`get_default_color()`；调用者在确定后提交属性。新旧颜色预览和透明度条使用棋盘显示alpha。

```cpp
auto dialog = make_shared<easyvr::color_dialog>(U"choose_color");
dialog->set_color(0x4080c0ffu);
dialog->show_dialog(owner);
```

### `easyvr/dialog/font_dialog.h`

`font_dialog : dialog_window`选择系统已安装字体。上方可输入字体名称，下方列出全部系统字体；右侧编辑整数字号、粗体和斜体，底部实时预览。字体名称按系统字体集合校验，忽略大小写和两侧空白，返回系统规范名称。无效名称、零字号、溢出数值或渲染器无法处理的字号会显示错误并禁止确定。

|接口|用途|
|---|---|
|`explicit font_dialog(const u32string &name)`|创建字体对话框|
|`const font_t &get_font() const`、`void set_font(const font_t &value)`|读取或设置字体；`font_t`包含family、uint64_t类型的size、bold和italic|
|`const font_t &get_default_font() const`、`void set_default_font(const font_t &value)`|配置“默认值”按钮恢复的字体|
|`bool get_accepted() const`|是否通过确定接受修改|
|`const vector<u32string> &get_font_family_list() const`|读取系统字体名称列表|
|`shared_ptr<dialog_future> show_dialog(window &owner_window)`|记录原始字体并以模态方式显示|

取消、关闭或隐藏对话框时恢复原始字体。确定后保留字体，可在on_closed事件中读取。大字号的预览会缩小以适应预览区，返回值保留所选字号。

```cpp
auto dialog = make_shared<easyvr::font_dialog>(U"choose_font");
dialog->set_font(easyvr::font_t{U"Segoe UI", 24u, true, false});
dialog->set_default_font(easyvr::font_t{});
dialog->show_dialog(owner);
```

### `easyvr/dialog/messagebox.h`

`messagebox : dialog_window`显示消息、Windows系统图标和操作按钮。

消息按照当前字体自动换行，优先在单词／路径分隔处折行，长连续字符按字素边界折行。窗口随内容适度增高，超长消息通过滚动条或指向正文的手柄摇杆阅读，字号保持原值。`get_message()`始终返回输入原文，保留原有CRLF和完整路径；显示折行独立于原文。正文为只读显示区，操作按钮位于正文下方。



|类型|成员与含义|
|---|---|
|`messagebox_icon_t`|`none=0`、`error=0x10`、`question=0x20`、`warning=0x30`、`information=0x40`|
|`messagebox_button_set_t`|`ok=0`、`ok_cancel=1`、`abort_retry_ignore=2`、`yes_no_cancel=3`、`yes_no=4`、`retry_cancel=5`|
|`messagebox_result_t`|`none=0`、`ok=1`、`cancel=2`、`abort=3`、`retry=4`、`ignore=5`、`yes=6`、`no=7`|
|`messagebox_button_t`|公开字段`u32string result`和`u32string text`，用于自定义按钮|

|接口|用途|
|---|---|
|`explicit messagebox(const u32string &name)`|创建实例，默认一个确定按钮|
|`const u32string &get_message() const`、`set_message(const u32string &)`|读写消息文字|
|`messagebox_icon_t get_icon() const`、`set_icon(messagebox_icon_t)`|读写系统图标；实例默认none|
|`const vector<messagebox_button_t> &get_button_list() const`、`set_button_list(const vector<messagebox_button_t> &)`|读写自定义按钮列表；结果和文字非空，结果唯一|
|`const shared_ptr<dialog_future> &get_result_future() const`|读取show_dialog或便捷show所创建的异步结果；显示前为空|
|`void set_button_set(messagebox_button_set_t value)`|使用本地化的标准按钮组合|
|`messagebox_result_t get_result_enum() const`|将标准窗口结果转换为枚举；自定义结果返回none|
|`static shared_ptr<messagebox> show(window &owner,const u32string &message,const u32string &title = U"",messagebox_button_set_t button_set = messagebox_button_set_t::ok,messagebox_icon_t icon = messagebox_icon_t::information)`|创建、配置并显示消息框，返回可继续订阅事件的实例|

实例`dialog.show()`调用继承的零参数窗口显示接口，`dialog.show_dialog(owner)`显示模态窗口；静态便利重载`messagebox::show(owner,message,...)`创建新的模态消息框。InputBox同样保留零参数实例show。

三个消息框枚举的数值与VB／Win32一致。C++底层类型显式为uint32_t。

空标题使用系统语言的默认标题。按钮结果同时保存在继承的`get_dialog_result()`中；标题栏关闭返回`"cancel"`。便捷调用返回后继续运行应用主循环，使用`on_closed`或`get_result_future()->is_done()`读取完成状态，再调用`get_result_enum()`；事件回调内继续异步处理。原有实例的`show()`和`show_dialog(owner)`可继续使用。

```cpp
auto notification = easyvr::messagebox::show(owner, U"导出成功", U"导出", easyvr::messagebox_button_set_t::ok, easyvr::messagebox_icon_t::information);
```

### `easyvr/dialog/inputbox.h`

`inputbox : dialog_window`显示提示、单行输入框、确定和取消按钮。

|接口|用途|
|---|---|
|`explicit inputbox(const u32string &name)`|创建输入对话框|
|`get_prompt()/set_prompt(const u32string &)`|读写提示文字|
|`const u32string &get_text() const`、`set_text(const u32string &)`|读写输入值|
|`bool get_accepted() const`|区分确认的空字符串与取消|
|`get_max_length()/set_max_length(uint64_t)`|读写输入长度约束|
|`get_charset()/set_charset(const u32string &)`|读写允许输入的字符集合|
|`static shared_ptr<inputbox> show(window &owner,const u32string &prompt,const u32string &title = U"",const u32string &initial_text = U"")`|创建并显示输入框；返回实例供`on_closed`读取accepted和text|

确定后的窗口结果是UTF-8输入字符串，取消结果为`"cancel"`。判断是否确定应读取`get_accepted()`，输入文字本身可以等于cancel。

### `easyvr/dialog/file_dialog.h`

`file_dialog : dialog_window`是打开／保存对话框的公共基类。界面顶部为紧凑的后退、前进、上一级系统字形按钮、地址栏和Go图标。导航按钮和列表行高为40逻辑像素，图标具有悬停提示；地址栏Enter可跳转。后退／前进恢复访问历史，新目录导航清除前进分支。下方保留快捷位置、带系统图标的文件详细列表，底部文件名与文件类型左对齐两行，打开／保存与取消按钮在右侧竖排。目录和图标后台加载，读取失败显示错误。实际选择使用文件真实路径，显示名可以来自Windows Shell和`desktop.ini`。

`file_filter_t`包含`u32string name`和`vector<u32string> pattern_list`。名称用于文件类型显示，模式支持`*`和`?`，大小写按Windows规则比较；`*.*`表示所有文件。每个类型可包含多个模式，文件夹始终显示。

|接口|用途|
|---|---|
|`u32string get_directory() const`|读取当前目录|
|`bool set_directory(const u32string &value)`|切换到有效目录；失败保留当前目录并设置错误说明|
|`const u32string &get_filename() const`、`set_filename(const u32string &)`|读写文件名，允许相对当前目录的路径|
|`const u32string &get_selected_path() const`|确定后的完整路径；取消为空|
|`const u32string &get_status_text() const`|读取实际状态或错误说明|
|`bool get_loading() const`|查询当前目录后台请求是否正在处理|
|`const vector<file_filter_t> &get_filter_list() const`、`set_filter_list(const vector<file_filter_t> &)`|配置非空文件类型列表；默认所有文件，设置后选择第0项|
|`size_t get_filter_index() const`、`set_filter_index(size_t value)`|读写从0开始的类型索引；切换后刷新列表并保留文件名|

类型名称和模式列表必须非空，模式只描述文件名。用户输入显式文件名仍可打开或保存其它扩展名；类型列表决定浏览时显示哪些文件。

### `easyvr/dialog/file_open_dialog.h`

`file_open_dialog : file_dialog`通过`explicit file_open_dialog(const u32string &name)`创建。确定时检查所选路径是实际存在的普通文件。双击文件夹进入该目录；双击文件执行打开。确定后的窗口结果为UTF-8完整路径。

### `easyvr/dialog/file_save_dialog.h`

`file_save_dialog : file_dialog`通过`explicit file_save_dialog(const u32string &name)`创建。确定后返回路径，由调用者执行写入。

覆盖已有文件时弹出模态messagebox。只有选择Yes后返回路径；No或Cancel保留保存对话框、文件名和文件类型供继续编辑。确认期间文件发生变化会重新请求确认，取消或关闭父窗口会完成相关模态结果。应用直接保存当前文件时可直接写入；通过保存对话框选择其他已有文件时使用默认覆盖确认。

|接口|用途|
|---|---|
|`bool get_confirm_overwrite() const`、`set_confirm_overwrite(bool value)`|启用或关闭已有文件的覆盖确认，默认true|
|`const u32string &get_default_extension() const`、`set_default_extension(const u32string &value)`|配置默认扩展名，可传`easyvrui`或`.easyvrui`；空值从选定类型中推导|

文件名缺少扩展名时追加默认扩展名。类型推导使用第一个形如`*.easyvrui`的具体模式。显式文件扩展名保留。

```cpp
auto dialog = make_shared<easyvr::file_save_dialog>(U"save_design");
dialog->set_filter_list({easyvr::file_filter_t{U"EasyVR UI", {U"*.easyvrui"}}, easyvr::file_filter_t{U"All files", {U"*.*"}}});
dialog->set_filename(U"window1");
dialog->show_dialog(owner);
```

## 编辑与页签关闭接口

`tabcontrol::get_page_close_button_visible()/set_page_close_button_visible(bool)`控制页签关闭图标，默认false。`on_page_close`发出关闭请求，事件数据包含`page_id:uint64_t`和`index:int64_t`；应用确认保存后移除对应页面。激光点击关闭图标或聚焦页签时按Delete均可请求关闭。

`text_editor::undo()`和`redo()`返回bool，表示是否恢复了一项编辑。具有编辑器焦点时，Ctrl+Z、Ctrl+Y和Ctrl+Shift+Z优先处理文本撤销／恢复。菜单项可通过`submenu`继续嵌套，分隔线使用菜单项的separator属性；`&A`和`(&A)`表示助记键。

应用存在显示中的窗口时，SDK保护本进程控制台的Ctrl+C，使其作为界面快捷键处理。最后一个显示窗口关闭后释放保护；Ctrl+Break保持控制台原有行为。

## 集合控件空白点击与默认输入法

`easyvr/control/selection_control.h`声明`selection_control : text_control`，是`item_control`、`grid`和`treeview`的公共基类；`listbox/combobox`继承`item_control`，`listview`继承`grid`。

|接口|用途|
|---|---|
|`bool get_clear_selection_on_blank_click() const`|读取空白点击是否清除项选择，默认false|
|`void set_clear_selection_on_blank_click(bool value)`|设置空白点击的选择规则，参与属性容器读写|
|`on_clear_selection_on_blank_click_changed`|布尔配置变化事件，沿用`property/old/new`事件数据|
|`virtual bool is_blank_at(double local_left, double local_top) const`|判断控件本地坐标是否为项目区域内的空白；派生控件可覆盖|
|`virtual void clear_selection()`|清除当前项选择；自定义派生类负责实现|

listbox、treeview、grid和listview点击项目区域的空白时，退出单元格文本编辑，释放原文本焦点并收起IME/layout，同时保留集合控件的键盘导航焦点。`clear_selection_on_blank_click = true`时还会清除项选择；false时保留项选择。表头、列宽调节区、滚动条和弹出选项属于各自的交互区域。点击其它控件时，焦点按实际点击目标转移；Tab和Shift+Tab继续参与正常导航。

`engine_configuration::select_input_provider(id, completion, default_provider)`的第三个参数默认false。选择IME时传true，请求成功后将其设为持久默认输入法；配置保存在`%USERPROFILE%\easyvr\ime.json`。`provider_info_t::default_provider`是默认false的bool字段，表示该IME是否为持久默认项；`active`表示查询会话当前使用的组件，各会话分别记忆选择。切换对话框的“设为默认输入法”复选框反映选中IME的默认状态，点击确定才提交；取消保留原默认配置。已经激活的IME同样可以设为默认项。
