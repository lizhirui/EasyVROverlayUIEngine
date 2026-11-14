# Python API参考

## 图标工具栏与悬停提示

`toolbar`、`toolbutton`、`tooltip`可从`easyvr`、`easyvr.control`或各自同名子模块导入。构造函数均为`组件名(name)`，只接收不可变的名称。`toolbar`继承`container_control`，`toolbutton`继承`button`，`tooltip`继承`text_control`。

|组件|读写属性及方法|
|---|---|
|`toolbar`|`tool_size`、`get_tool_size()/set_tool_size(value)`：正方形工具格边长，默认40，必须为正整数|
|`toolbar`|`spacing`、`get_spacing()/set_spacing(value)`：有限非负间距，默认6.0，布局向上取整为像素|
|`toolbutton`|`icon_source`、`get_icon_source()/set_icon_source(value)`：drawing_image或None，图像变化触发`on_icon_source_changed`|
|`toolbutton`|`tooltip_text`、`get_tooltip_text()/set_tooltip_text(value)`：悬停说明，空字符串关闭提示|
|`tooltip`|`target`、`get_target()/set_target(value)`：同一运行时的control或None；目标销毁或dispose后查询返回None|
|`tooltip`|`text`、`get_text()/set_text(value)`：说明内容；`font/foreground_color/background_color`设置提示样式|

通过`toolbar.control_list.add(item)`等集合操作组装工具栏，并设置工具栏的`rect`。可见子控件按集合顺序横排，隐藏项不占位，工具格垂直居中。空间不足时只显示可完整容纳的工具格，溢出项也从命中和Tab焦点候选中排除。工具按钮仅显示居中、保持宽高比的图标，内边距为6像素；整个按钮区域响应`on_click`，并继承禁用、悬停和焦点行为。

```python
from easyvr import drawing_image, toolbar, toolbutton, tooltip
bar = toolbar("main_toolbar")
bar.rect.width = 200
bar.rect.height = 40
item = toolbutton("tool_add")
item.icon_source = drawing_image(1, 1, bytes([120, 210, 255, 255]))
item.tooltip_text = "Add an item"
bar.control_list.add(item)
window_main.control_list.add(bar)
help = tooltip("entry_help")
help.target = textbox_entry
help.text = "Enter the text to translate."
window_main.control_list.add(help)
```

示例中的`window_main`和`textbox_entry`由应用创建，textbox_entry属于window_main。独立tooltip默认零矩形，不增加指针命中区域或Tab焦点；将其加入目标所属窗口中的容器即可。提示随悬停显示和消失，隐藏或禁用目标也会收起提示。文本按字素边界换行并保持字号，提示框约束在窗口内容区域，高度不足时显示省略号。工具按钮自动使用同一套提示行为。

`toolbar.tool_size/spacing`、`toolbutton.tooltip_text`和`tooltip.text`参与属性容器读写，并通过继承的`on_property_changed`通知变化。图像及目标关联使用对应属性或setter设置。

`control.get_input_rectangle()`返回脱离控件的`rect`值对象，坐标相对控件本地输入区，默认覆盖整个控件。Python派生类可覆写同名方法并返回`rect`。`combobox.open_dropdown()`、`close_dropdown()`和`get_is_dropdown_open()`分别展开、收起和查询下拉列表。

## 菜单与grid

以下类型可从`easyvr`或`easyvr.control`导入。`menu_container`派生自`container_control`；`menubar/menuitem`派生自`menu_container`。`grid`派生自`selection_control`，`listview`派生自`grid`。`menubar(name)`、`menuitem(name)`和`grid(name)`仅要求不可变的名称。

### 窗口菜单

`window.menu`读写`menubar`或`None`，也可调用`get_menu()/set_menu(value)`，变化触发`on_menu_changed`。菜单栏位于标题栏下方，参与窗口内容区域布局。

```python
from easyvr import menubar, menuitem

menubar_main = menubar("main_menu")
menuitem_file = menuitem("file")
menuitem_file.text = "File"
menuitem_save = menuitem("save")
menuitem_save.text = "Save"
menuitem_save.shortcut = "Ctrl+S"
menuitem_file.submenu.add(menuitem_save)
menubar_main.item_list.add(menuitem_file)
window_main.menu = menubar_main
```

示例中的`window_main`是应用已创建的窗口；菜单执行回调通过`menuitem_save.on_click += handler`注册。

|对象|属性、方法及用途|
|---|---|
|`menu_container`|只读`item_list`；`get_menubar()`取得所属菜单栏；`on_item_added/on_item_removed`通知集合变化；继承通用容器子项接口|
|`menuitem`|读写`text/shortcut/checkable/checked/separator/icon`，具有对应`get_*/set_*`；只读`submenu`与`get_submenu()`取得子菜单集合|
|`menubar`|读写`font/row_height`及对应`get_*/set_*`；`open()`、`close(restore_focus = True)`、`get_is_open()`、`get_is_submenu_open(item)`控制和查询展开状态|
|`menubar`|`invoke_item(item)`执行，`hover_item(item)`更新指向项；`handle_key(key, shift = False, ctrl = False, alt = False, meta = False)`返回按键是否消费|

菜单项提供`on_text_changed/on_icon_changed/on_shortcut_changed/on_checkable_changed/on_checked_changed/on_separator_changed`；菜单栏提供`on_font_changed/on_row_height_changed`。两者均有`on_opening/on_closed`，菜单项执行使用继承的`on_click`。

`menuitem_collection`通过菜单的`item_list/submenu`获取，支持`len()`、迭代、`in`、`[index/name]`和`del`。方法包括`get_size()`、`is_empty()`、`contains(item/name)`、`get_item(index/name)`、`get_index(item/name/index)`、`get_item_list()`、`add/append(item)`、`insert(index, item)`、`extend(item_list)`、`remove(item/name/index)`、`pop(index = -1)`和`clear()`。名称在集合内唯一；索引读取支持Python负索引。

### grid数据与编辑

|类型|接口|
|---|---|
|`grid_column(text = "", width = 160, editable = True)`|可写字段`text/width/editable`|
|`grid_cell(row = 0, column = 0)`|可写字段`row/column`，索引从0开始|
|`grid_selection_mode`|`cell/row`|
|`grid_cell_render`|回调数据，只读`cell/rectangle/value/selected/hovered/editing`；rectangle为left、top、width、height四元组|

单元格值支持`str`、有符号64位范围的`int`、有限`float`和`bool`。`grid(name)`的可写属性为`column_list/row_count/selected_index/selection_mode/multi_select/scroll_offset/horizontal_scroll_offset/row_height/header_height/read_only/edit_text`；只读属性为`editing/edit_cell/edit_error/selected_cell_list`。

|方法|用途|
|---|---|
|`get_column_list()/set_column_list(value)`、`get_row_count()/set_row_count(value)`|列定义及行数|
|`get_cell_value(row, column)`、`set_cell_value(row, column, value)`|数据读写|
|`set_data_provider(row_count, reader, writer = None)`|reader(row, column)返回值；writer(row, column, value)处理写入|
|`refresh_data()`|通知外部数据已更新|
|`set_cell_renderer(renderer)`|renderer(context, cell)绘制可见单元格；None恢复默认|
|`set_edit_validator(validator)`|validator(cell, value)校验编辑；None清除校验器|
|`get_value_text(value)`|静态方法，将值转为文本|
|`select_cell(row, column, extend = False, toggle = False)`、`clear_selection()`、`get_cell_selected(row, column)`|选择控制|
|`get_cell_at(left, top)`、`get_cell_rectangle(row, column)`|命中和矩形查询；矩形为四元组|
|`get_vertical_scrollbar_visible()/get_horizontal_scrollbar_visible()`|滚动条状态|
|`get_visible_row_count()/get_maximum_scroll_offset()/get_maximum_horizontal_scroll_offset()`|可见行数及滚动上限|
|`set_column_width(column, value)`|调整列宽|
|`begin_scrollbar_drag(left, top)/update_scrollbar_drag(left, top)/end_scrollbar_drag()`|滚动条拖动|
|`begin_edit(row, column)`、`commit_edit()`、`commit_edit(value)`、`cancel_edit()`|编辑生命周期，begin/commit返回bool|

writer和validator可返回`None`表示成功、bool表示结果、字符串表示失败原因，或`(bool, str)`同时给出结果与原因。数据提供器的写入需由writer更新实际数据源。派生类可覆盖`read_cell_value(row, column)`、`write_cell_value(row, column, value)`和`render_cell(context, cell)`；写入覆盖采用相同返回约定。

事件为`on_column_list_changed/on_column_width_changed/on_column_click/on_selection_changed/on_cell_double_click/on_cell_value_changed/on_scroll_offset_changed/on_horizontal_scroll_offset_changed/on_row_height_changed/on_header_height_changed/on_edit_started/on_edit_committed/on_edit_cancelled/on_edit_failed`。事件使用与其它控件相同的`+=/-=`订阅方式。

单击可编辑单元格即可编辑，IME定位到当前编辑单元格的可见矩形。只读列用于选择和查看。`selection_mode`在属性容器中使用`grid_selection_mode.cell/row`枚举值。

### 设计器接口边界

Form Designer是独立app，设计文件扩展名为`.easyvrui`，可导出Python和C++设计代码。属性面板propertygrid属于该app内部派生控件，普通应用使用通用grid。生成的Python设计类通过本节所述API创建控件、配置属性并组装容器。

本文描述Python接入层公开的模块、类型、属性、方法、事件及调用规则。接口名称以当前`easyvr`包和`engine_interface_native`扩展的实际导出为准。下文签名中的`self`省略，`-> None`表示调用完成后返回`None`。

## 1.导入与运行约定

### 1.1.应用组成

Python应用需要能够导入`repo/sdk/api/python`下的`easyvr`包，以及与当前Python版本、位数匹配的预编译`engine_interface_native.pyd`。扩展采用DLL链接时，还需匹配的`engine_interface.dll`；采用静态链接时，原生库已包含在扩展内。API源码通过`PYTHONPATH`或应用自行设置的模块搜索路径引入。`EASYVR_NATIVE_DIR`可指定原生扩展所在目录；`EASYVR_ENGINE_INTERFACE`可指定原生库路径，加载器会同时使用其父目录搜索扩展。它们是本地模块加载配置。

Python API运行部分使用标准库和预编译扩展。应用自己的Python依赖记录在对应应用目录的`requirements.txt`。示例应用位于`repo/app/demo/python`，其控件派生类属于应用示例。

```python
from easyvr import button, rect, run, window

window_main = window("main")
window_main.title = "Example"
button_ok = button("ok")
button_ok.rect = rect(40, 90, 180, 44)
button_ok.text = "OK"
window_main.control_list.add(button_ok)
window_main.show()
run("example")
```

### 1.2.模块与命名空间

Python中这些名称都是模块或包。各模块重新导出的类与原生扩展中的同名类是同一个Python类型。

|导入位置|公开名称与用途|
|---|---|
|`easyvr`|顶层便捷入口；导出基础值、主要控件、运行函数、配置对象和输入组件类型，完整清单见下表|
|`easyvr.application`|`run`、`set_session_name`、`pump`、`show_input_ui`、`hide_input_ui`、`launch_application`、`get_application_snapshot_list`、`terminate_application`、`close_application_window`|
|`easyvr.engine_configuration`|配置类`engine_configuration`和共享配置对象`configuration`|
|`easyvr.common.color`|`color`|
|`easyvr.common.rect`|`rect`|
|`easyvr.common.font`|`font`|
|`easyvr.common.error`|`get_error_language`、`select_error_language`、`get_localized_error`、`create_language_error`|
|`easyvr.geometry`|`vec3`、`quat`、`pose`；各类型也可从同名子模块导入|
|`easyvr.control`|全部控件类型和三种控件集合；各类型也可从同名子模块导入|
|`easyvr.event`|`event_data`、`event_hook`、`event_source`；各名称也可从同名子模块导入|
|`easyvr.render`|`render_context`、`drawing_path`、`drawing_image`、`drawing_fill_rule`；各名称也可从同名子模块导入|
|`easyvr.client.drawing_context`|`drawing_context`|
|`easyvr.client.dialog_future`|`dialog_future`|
|`easyvr.input`、`easyvr.input.input_provider`|`input_provider`、`input_role`、`input_provider_state`、`provider_info`、`input_ui_state`、`input_event`|
|`engine_interface_native`|上述类型，以及属性容器、枚举、事件容器、绘图记录和文本测量等扩展入口|
|`easyvr.driver.ipc.native_module`|公开加载后的`engine_interface_native`模块对象，供需要扩展入口的代码使用|

`easyvr.common`、`easyvr.client`、`easyvr.driver`及`easyvr.driver.ipc`包本身没有额外的便捷类型导出；使用表中的具体模块。

顶层`easyvr`的`__all__`如下：

|类别|名称|
|---|---|
|基础值|`rect`、`color`、`font`、`pose`、`quat`、`vec3`|
|控件|`control_base`、`control`、`text_control`、`item_control`、`container_control`、`panel`、`tabpage`、`tabcontrol`、`window`、`label`、`textbox`、`combobox`、`listbox`、`button`|
|控件集合|`control_collection`、`tabpage_collection`|
|事件|`event_data`|
|配置|`engine_configuration`、`configuration`|
|输入组件|`input_role`、`input_provider`、`input_provider_state`、`provider_info`、`input_ui_state`、`input_event`|
|绘图|`drawing_context`、`drawing_path`、`drawing_image`、`drawing_fill_rule`|
|运行及语言|`run`、`set_session_name`、`pump`、`show_input_ui`、`hide_input_ui`、`launch_application`、`get_application_snapshot_list`、`terminate_application`、`close_application_window`、`get_error_language`、`select_error_language`|

例如，`control_item_collection`从`easyvr.control`导入，`event_hook`从`easyvr.event`导入，`render_context`从`easyvr.render`导入。`property_container`、`tab_position`、`drawing_path_segment`和`drawing_path_operation`使用`engine_interface_native`入口。

### 1.3.参数、返回值与数据类型

接口表使用Python类型描述。绑定中明确声明名称的参数可使用关键字实参；部分直接映射的方法只注册了位置参数。下文签名中的`/`表示应按位置调用，表中用于解释的参数名不代表绑定接受同名关键字。

|类型|调用约定|
|---|---|
|`str`|Unicode文本；控件名称、显示文本、字体族等均使用普通Python字符串|
|`int`|无符号64位字段接受`0`至`2**64-1`；颜色接受`0`至`2**32-1`；有符号64位字段接受`-(2**63)`至`2**63-1`|
|`float`|对应双精度数值；空间位置、旋转角度、缩放和绘图坐标按接口要求校验有限性及范围|
|`bool`|开关；应用代码应传`True`或`False`|
|`None`|没有对象、没有选中项或可选值缺失；具体含义见对应接口|
|`list`、`set`|从属性读取时通常得到快照；修改快照后需要重新赋回属性。专门的集合类型见集合章节|
|`dict`及可JSON转换的数据|用于模态结果、异步完成响应和原生消息辅助接口；支持`None/bool/int/float/str/bytes/list/tuple/dict`，字典键使用`str`|

文本位置按Unicode码点计数，与Python的`len(text)`和切片索引一致。组合字符、变体选择符及多码点表情可能占多个位置；用户交互中的光标移动与删除会按文本边界处理，程序设置选区时应使用合法文本位置。

### 1.4.对象、线程与更新

控件及窗口在创建线程上使用；容器中的对象属于同一应用运行环境。`begin_invoke()`用于从其他线程安排创建线程上的工作，实际执行依赖应用继续调用`run()`或`pump()`。回调应尽快返回；耗时工作可移交后台线程，再通过`begin_invoke()`更新控件。

普通控件构造函数统一为`类型(name: str)`。`name`不能为空，不能包含空字符；构造后只读。同一集合内名称唯一，重复添加名称会抛出异常。一个控件同时只能有一个父容器，也不能形成循环父子关系。

控件属性在应用内读写。影响显示的属性修改会安排重新绘制；自定义绘图依赖的普通Python成员变化后，调用`invalidate()`。应用循环处理输入、事件和待提交更新。`render()`返回后，本次绘图由框架统一提交；绘图回调中按顺序调用绘图接口即可。

## 2.基础值类型

### 2.1.rect

导入：`from easyvr import rect`。

构造：`rect(left: int = 0, top: int = 60, width: int = 160, height: int = 40)`。

|成员|读写|用途|
|---|---|---|
|`left: int`|读写|逻辑矩形左边位置|
|`top: int`|读写|逻辑矩形上边位置|
|`width: int`|读写|逻辑宽度|
|`height: int`|读写|逻辑高度|
|`a == b -> bool`|运算符|逐字段比较|

四个字段均为无符号64位整数。独立`rect`对象保存自己的值；从`control.rect`或`control.get_rect()`取得的对象是与该控件关联的视图，因此`button_ok.rect.left = 80`会直接更新控件。将独立矩形赋给`control.rect`时按值写入。控件矩形要求`width > 0`、`height > 0`。

普通子控件的位置相对于父容器；窗口的`rect.left/top`不参与空间定位，窗口位置使用`position`。

### 2.2.color

构造：`color(value: int | color = 0)`。静态方法`color.parse(value: int | color, /) -> color`使用相同的取值规则。

颜色整数始终为`0xRRGGBBAA`：高24位为RGB，最低8位为透明度；`0`完全透明，`255`完全不透明。构造和`parse()`接受32位无符号整数或已有`color`；字符串和`bool`不属于颜色构造参数。

|成员|返回类型|用途|
|---|---|---|
|`value`、`rgba32`|`int`|只读的完整32位颜色值|
|`r`、`g`、`b`、`a`、`alpha`|`int`|只读分量，范围`0`至`255`；`alpha`与`a`相同|
|`get_rgba()`|`list[int]`|依次返回红、绿、蓝、透明度四个分量|
|`get_hex()`|`str`|返回带`0x`前缀的八位十六进制颜色文本|
|`create_with_alpha(alpha: int, /)`|`color`|返回替换透明度后的新颜色；`alpha`范围`0`至`255`|
|`int(value)`、`value.__index__()`|`int`|取得完整颜色整数；允许用于需要整数索引协议的位置|
|`str(value)`|`str`|与`get_hex()`相同|
|`a == b`|`bool`|比较完整颜色值|

控件颜色属性接受颜色整数，也接受`color`对象；读取控件颜色属性得到`int`。绘图方法的颜色参数使用整数，可通过`int(color_object)`显式转换。

### 2.3.font

构造：`font(family: str = "Segoe UI", size: int = 18, bold: bool = False, italic: bool = False)`。

|只读成员|用途|
|---|---|
|`family: str`|系统字体族名称|
|`size: int`|字体逻辑大小，对应无符号64位整数|
|`bold: bool`|粗体|
|`italic: bool`|斜体|
|`a == b -> bool`|逐字段比较|

将字体赋给控件时，`family`须非空且不含空字符，`size`须大于`0`。修改字体时创建新对象，例如`textbox_text.font = font("Microsoft YaHei UI", 22)`。字体来自系统字体族。

### 2.4.vec3

构造：`vec3(x: float = 0.0, y: float = 0.0, z: float = 0.0)`。`x/y/z`只读。

|签名|用途|
|---|---|
|`a == b -> bool`|按双精度epsilon和数值规模逐分量近似比较；非有限分量不相等|
|`a + b -> vec3`|逐分量相加|
|`a - b -> vec3`|逐分量相减|
|`value * scalar -> vec3`、`scalar * value -> vec3`|乘标量|
|`calculate_dot_product(other: vec3, /) -> float`|点积|
|`calculate_cross_product(other: vec3, /) -> vec3`|叉积|
|`get_length() -> float`|向量长度|
|`get_normalized() -> vec3`|返回单位向量；方向为零、过小或含非有限数值时报错|
|`convert_to_tuple() -> tuple[float, float, float]`|返回`(x, y, z)`|

空间位置用米，窗口欧拉角用度。修改窗口位置时整体赋值，例如`window_main.position = vec3(0.1, 0.0, 0.0)`。

### 2.5.quat

构造：`quat(x: float = 0.0, y: float = 0.0, z: float = 0.0, w: float = 1.0)`。`x/y/z/w`只读，默认值为单位旋转。

|签名|用途|
|---|---|
|`a * b -> quat`|组合旋转；对向量而言先应用`b`，再应用`a`|
|`get_normalized() -> quat`|返回单位四元数；无效旋转时报错|
|`get_inverse() -> quat`|返回单位旋转的逆旋转|
|`rotate(value: vec3, /) -> vec3`|旋转向量|
|`get_euler_angle_vector() -> vec3`|返回以度表示的XYZ欧拉角|
|`convert_to_euler() -> vec3`|与`get_euler_angle_vector()`相同|
|`quat.get_axis(axis: vec3, angle: float, /) -> quat`|构造绕指定轴旋转`angle`度的四元数；调用者提供单位轴|
|`quat.create_from_euler(angle_list: vec3) -> quat`|从XYZ角度构造旋转|
|`quat.create_from_euler(x: float = 0.0, y: float = 0.0, z: float = 0.0) -> quat`|三个角度实参的构造形式|
|`quat.create_from_axis_basis(a: vec3, b: vec3, c: vec3, /) -> quat`|从旋转后的三个正交基轴构造旋转|
|`quat.blend(a: quat, b: quat, amount: float, /) -> quat`|对两个旋转进行归一化插值；`0.0`取`a`，`1.0`取`b`|
|`interpolate_spherical(other: quat, amount: float, /) -> quat`|以当前对象和`other`调用同一个旋转插值接口|

欧拉角组合满足`Rz * Ry * Rx`。欧拉角不是唯一表示，转回角度时可能得到等价角度。`interpolate_spherical()`与`blend()`都返回归一化线性旋转插值结果，名称中的`spherical`不代表恒角速度插值。

### 2.6.pose

构造：`pose(position: vec3 = vec3(), rotation: quat = quat())`。`position/rotation`只读。

|签名|用途|
|---|---|
|`a * b -> pose`、`a @ b -> pose`|组合两个位姿，先应用`b`再应用`a`|
|`get_inverse() -> pose`|返回逆位姿|
|`transform_point(value: vec3, /) -> vec3`|把局部点转换到该位姿所处参考系|

`pose`是空间计算的值类型。窗口公开的可配置位置和旋转分别为`position`与`rotation`。

## 3.控件继承树和公共约定

```text
control_base
└─control
  ├─text_control
  │ ├─label
  │ ├─button
  │ ├─textbox
  │ └─selection_control
  │   ├─item_control
  │   │ ├─combobox
  │   │ └─listbox
  │   ├─grid
  │   │ └─listview
  │   └─treeview
  └─container_control
    ├─panel
    ├─tabpage
    ├─tabcontrol
    └─window
```

派生类继承其所有祖先公开的属性、方法和事件。各节只新增本层成员，默认值也只描述本层新增或明确覆盖的值。

除`control_base`外，继承树上的类型均可使用`类型(name: str)`创建，也可在Python中派生。`control_base`是公共对象接口，由具体控件构造。

### 3.1.属性访问方法

属性表注册的每个可读属性`p`同时提供`get_p() -> T`；可写属性同时提供`set_p(value: T, /) -> None`。后文每一行属性都适用此规则，例如`get_background_color()`、`set_background_color(value)`。只读属性仅提供对应getter。

`item_list`使用专门的可修改集合视图，并有显式的`get_item_list()/set_item_list()`。`name/type/parent/disposed`和窗口状态等直接绑定属性的实际getter见对应方法表。事件属性用于订阅，不能替换成另一个事件容器。

### 3.2.control_base

|属性|读写|用途|
|---|---|---|
|`name: str`|只读|构造时确定的对象名称|
|`type: str`|只读|对象的控件类型名称；Python派生类沿用对应原生控件类型|
|`parent: control_base \| None`|只读|所属控件容器；顶层对象为`None`|
|`disposed: bool`|只读|是否已经释放，初始为`False`|

|签名|用途|
|---|---|
|`get_name() -> str`|读取`name`|
|`get_type() -> str`|读取`type`|
|`get_parent() -> control_base \| None`|读取`parent`|
|`get_disposed() -> bool`|读取`disposed`|
|`invalidate() -> None`|请求重新绘制|
|`dispose() -> None`|释放对象及其相关资源；容器会连带处理子对象|
|`begin_invoke(callback: Callable[[], None], /) -> None`|安排在对象创建线程执行回调；对象失效后尚未执行的调用会取消|
|`process_input(event: event_data, /) -> None`|处理分发给对象的输入；可由派生类覆盖|
|`get_property_container(destination: property_container \| None = None) -> property_container`|将本类型及祖先的已注册属性写入容器并返回；省略目标时创建新容器|
|`set_property_container(value_list: property_container, /) -> None`|按各属性的类型与约束批量赋值；仅处理已出现的可写属性|

批量设置使用`property_container`对象。只读项和未注册项不会写入控件；派生类可处理自己增加的属性。赋值校验失败会抛出异常，已完成的先前赋值可能保留，调用者应在提交前准备合法值。

|事件|用途|
|---|---|
|`on_disposed`|对象释放|
|`on_property_changed`|注册属性发生变化；`event.data`包含`property`、`old`、`new`|
|`on_controller_input`|来自手柄的连续状态和按键信息|

### 3.3.control

通用可视控件，增加矩形、背景、可见性、可用性及Tab顺序。

|属性|类型与初始值|用途|
|---|---|---|
|`rect`|`rect(0, 60, 160, 40)`|控件逻辑矩形，可修改子字段|
|`background_color`|`int = 0x162738FF`|背景色|
|`visible`|`bool = True`|是否显示|
|`enabled`|`bool = True`|是否接受交互|
|`tab_index`|`int = 0`|Tab导航排序，使用无符号64位整数|

这些属性分别提供`get_rect()/set_rect()`、`get_background_color()/set_background_color()`、`get_visible()/set_visible()`、`get_enabled()/set_enabled()`、`get_tab_index()/set_tab_index()`。

|签名|用途|
|---|---|
|`show() -> None`|显示控件|
|`hide() -> None`|隐藏控件|
|`focus() -> None`|请求将焦点转移到该控件|
|`activate() -> None`|执行控件的程序化激活动作，例如触发按钮点击或项目选择|
|`is_focusable() -> bool`|查询是否可获得键盘焦点；普通`control`默认`False`，派生类可覆盖|
|`get_content_top() -> float`|取得顶部内容偏移；普通控件为`0.0`，窗口会计入标题栏及控制环|
|`render(context: drawing_context, /) -> None`|绘制控件主体，可覆盖|
|`render_overlay(context: drawing_context, /) -> None`|绘制弹出菜单等覆盖内容，可覆盖|

Tab导航只选择当前窗口可见、可用、可聚焦的控件，`Tab`前进、`Shift+Tab`后退。`tab_index = 0`按坐标排序；可显式指定正值控制顺序。具体排序及循环规则见后面的焦点章节。

|事件|用途|
|---|---|
|`on_background_color_changed`|背景色变化|
|`on_visible_changed`|可见性变化|
|`on_enabled_changed`|可用性变化|
|`on_tab_index_changed`|Tab顺序变化|
|`on_moved`|二维位置变化；窗口中还用于通知三维位置变化|
|`on_size_changed`|逻辑尺寸变化；窗口物理比例变化也会发出尺寸通知|
|`on_pointer_enter`|激光指针进入|
|`on_pointer_leave`|激光指针离开|
|`on_pointer_move`|激光指针移动|
|`on_pointer_down`|激光触发按下|
|`on_pointer_up`|激光触发松开|
|`on_click`|完成点击|
|`on_scroll`|滚动输入|
|`on_focus_in`|获得焦点|
|`on_focus_out`|失去焦点|
|`on_key_down`|键盘按下|
|`on_key_up`|键盘松开|

### 3.4.text_control

提供文字显示相关样式。该基类只增加样式；具体的`text`由`label/button/textbox/combobox`等类型提供。

|属性|类型与初始值|用途|
|---|---|---|
|`foreground_color`|`int = 0xD1DEF0FF`|文字前景色|
|`font`|`font()`|文字字体|

对应方法：`get_foreground_color() -> int`、`set_foreground_color(value, /) -> None`、`get_font() -> font`、`set_font(value, /) -> None`。

事件：`on_foreground_color_changed`在前景色改变时触发；`on_font_changed`在字体改变时触发。

### 3.5.item_control

带字符串项目、单项选择和按行滚动的基类，默认可聚焦。

|属性|类型与初始值|读写及用途|
|---|---|---|
|`item_list`|`control_item_collection`，初始为空|可修改集合；整体赋值接受`list[str]`|
|`selected_index`|`int = -1`|读写；`-1`表示未选择，其余值须是已有项目下标|
|`selected_item`|`str \| None = None`|只读；当前选中项目|
|`scroll_offset`|`int = 0`|读写；顶部项目的行偏移，超出可滚动范围时裁剪|
|`row_height`|`int = 32`|读写；每行的逻辑高度，须大于`0`|

对应方法：`get_item_list() -> list[str]`返回字符串快照，`set_item_list(value_list: list[str], /) -> None`替换全部项目；其余属性提供`get_selected_index()/set_selected_index()`、`get_selected_item()`、`get_scroll_offset()/set_scroll_offset()`、`get_row_height()/set_row_height()`。

修改项目集合可能清除超出范围的选中项，并将滚动位置重置为起始处。事件为`on_item_list_changed`、`on_selected_index_changed`、`on_selection_changed`、`on_scroll_offset_changed`、`on_row_height_changed`，分别通知项目、索引、选择、滚动和行高变化。

### 3.6.container_control、panel和tabpage

`container_control`继承`control`，拥有子控件集合。

|成员|用途|
|---|---|
|`control_list: control_collection`|只读集合入口；使用集合的`add/insert/remove/clear`维护子控件|
|`get_child_list() -> list[control]`|返回全部子控件的快照|
|`get_active_child_list() -> list[control]`|返回当前活动的子控件快照；`tabcontrol`会按选中页筛选|
|`on_control_added`|子控件加入|
|`on_control_removed`|子控件移出|

`panel(name)`是普通容器；`tabpage(name)`是选项卡的内容容器。两者继承全部`container_control`接口，本层没有额外属性和事件。`tabpage`的页签文字由所属`tabcontrol.tabpage_list`保存，页面通过`control_list`添加内容。

## 4.具体控件

### 4.1.label

继承`text_control`。构造：`label(name: str)`。

|成员|用途|
|---|---|
|`text: str = ""`|读写显示文字|
|`get_text() -> str`|读取文字|
|`set_text(value: str, /) -> None`|设置文字|
|`on_text_changed`|文字变化|

标签默认不可聚焦，显示文字时不会因激光经过而添加普通按钮式悬停边框。

### 4.2.button

继承`text_control`。构造：`button(name: str)`。

|成员|用途|
|---|---|
|`text: str = ""`|读写按钮文字|
|`get_text() -> str`|读取文字|
|`set_text(value: str, /) -> None`|设置文字|
|`on_text_changed`|文字变化|
|继承的`on_click`|执行按钮业务逻辑|

按钮可聚焦。模态结果由窗口的`close(result)`确定，应用可在按钮点击处理函数中关闭所属窗口。

### 4.3.textbox

继承`text_control`。构造：`textbox(name: str)`。可聚焦并提供文本选择、编辑和滚动。

|属性|类型与初始值|读写及用途|
|---|---|---|
|`text`|`str = ""`|读写；文本内容|
|`read_only`|`bool = False`|读写；限制交互编辑|
|`multiline`|`bool = False`|读写；开启多行编辑与Enter换行|
|`horizontal_scrollbar_visible`|`bool = False`|读写；横向滚动条显示开关|
|`vertical_scrollbar_visible`|`bool = False`|读写；纵向滚动条显示开关|
|`max_length`|`int = 0`|读写；码点数量上限，`0`表示不限制|
|`charset`|`str = ""`|读写；允许输入的字符集合，空字符串表示不限制|
|`selection_start`|`int = 0`|读写；选区较小端位置|
|`selection_length`|`int = 0`|读写；选区码点长度|
|`selection_anchor`|`int = 0`|只读；选择开始端，用于保留拖选方向|
|`selection_active`|`int = 0`|只读；选择活动端，即当前插入位置所在端|
|`selected_text`|`str = ""`|只读；当前选区文本|

本表每项都有`get_属性名()`；可写项都有`set_属性名(value, /)`。例如`get_multiline()/set_multiline()`、`get_charset()/set_charset()`、`get_selection_start()/set_selection_start()`。字体、颜色和矩形使用继承属性。

|签名|用途|
|---|---|
|`select(start: int, length: int = 0) -> None`|按起始位置和长度选择；长度为`0`时移动插入位置|
|`set_selection(anchor: int, active: int, /) -> None`|指定有方向的选区两端；两端相同表示插入位置|
|`replace_selection(text: str, /) -> None`|用文本替换选区并更新插入位置|
|`replace_selected_text(value: str, /) -> None`|执行选中文本替换|
|`get_selected_text() -> str`|读取当前选区文本|

文本设置和替换会应用多行、字符集与长度约束；`\r\n`和`\r`归一化为`\n`，单行模式移除换行。过滤及截断保留完整的文本边界，不在组合字符内部截断。改变`max_length/charset`也会重新整理已有文本。选区位置会限制在有效范围内；非边界位置按选区方向向边界调整，零长度选择向前取边界。`charset`限制字符本身，不是正则表达式。启用多行且限制字符集时，需要允许`\n`。滚动条显示开关不会改变文本是否允许换行；需要多行编辑时同时设置`multiline = True`。

|事件|用途|
|---|---|
|`on_text_changed`|文本内容变化|
|`on_read_only_changed`|只读开关变化|
|`on_selection_changed`|选区或插入位置变化|
|`on_max_length_changed`|长度限制变化|
|`on_charset_changed`|允许字符集合变化|
|`on_multiline_changed`|多行开关变化|
|`on_horizontal_scrollbar_visible_changed`|横向滚动条开关变化|
|`on_vertical_scrollbar_visible_changed`|纵向滚动条开关变化|
|`on_text_input`|文本编辑输入通知|
|`on_composition_changed`|组合文本状态通知；该事件是当前公开绑定的一部分|

纵向内容可滚动时，将激光指向文本框后，使用对应手柄摇杆上下滚动，偏转幅度决定速度；也可拖动滚动条。

### 4.4.combobox

继承`item_control`。构造：`combobox(name: str)`。

|属性|类型与初始值|用途|
|---|---|---|
|`editable`|`bool = False`|允许输入列表中不存在的新文本|
|`text`|`str = ""`|显示或编辑的文本；选择已有项时同步为该项目|

对应方法：`get_editable()/set_editable(value, /)`、`get_text()/set_text(value, /)`。事件为`on_editable_changed`、`on_text_changed`，以及`on_text_input`、`on_composition_changed`；项目和选择事件继承自`item_control`。

`editable = False`时，非空`text`必须匹配已有项目；设为空字符串可清除选择。`editable = True`时，新文本可以使`selected_index`变为`-1`。选中项目始终通过`selected_index/selected_item`读取。下拉展开由交互管理。

### 4.5.listbox

继承`item_control`。构造：`listbox(name: str)`。本层将默认`row_height`改为`30`，其余公开属性、方法和事件使用继承接口。

超过可显示行数时自动提供纵向滚动条。`scroll_offset`按项目行计数；激光指向列表时，可用对应手柄摇杆上下滚动，也可拖动滚动条。`selected_index = -1`取消选择。

### 4.6.tabcontrol

继承`container_control`。构造：`tabcontrol(name: str)`。

|属性|类型与初始值|读写及用途|
|---|---|---|
|`tabpage_list`|`tabpage_collection`，初始为空|只读集合入口，管理页面及页签文字|
|`selected_index`|`int = -1`|读写；当前页面下标，`-1`表示无选中页|
|`selected_page`|`tabpage \| None`|只读；当前页面对象|
|`tab_position`|`tab_position.top`|读写；接受枚举或`"top"/"bottom"/"left"/"right"`字符串|
|`tab_size`|`int = 36`|读写；页签栏厚度，须大于`0`|
|`tab_font`|`font()`|读写；页签字体|
|`tab_foreground_color`|`int = 0xD1DEF0FF`|读写；普通页签文字颜色|
|`tab_background_color`|`int = 0x162738FF`|读写；普通页签背景色|
|`selected_tab_foreground_color`|`int = 0xFFFFFFFF`|读写；选中页签文字颜色|
|`selected_tab_background_color`|`int = 0x316B9AFF`|读写；选中页签背景色|

除集合入口和`selected_page`外，本表属性提供`get_属性名()/set_属性名(value, /)`。`selected_page`只有属性入口。`tab_position`枚举从`engine_interface_native`导入，成员为`top/bottom/left/right`。

页面通过`tabpage_list.add(page, text)`添加。`tabcontrol`负责页签外观、切换和页面内容区域的安排；页面负责自己的子控件。`get_child_list()`返回全部页面，`get_active_child_list()`返回活动页面。主内容区域沿用容器背景，悬停效果作用于具体页签。

|事件|用途|
|---|---|
|`on_selected_index_changed`|选中页下标变化|
|`on_selection_changed`|页面选择变化|
|`on_tab_position_changed`|页签栏位置变化|
|`on_tab_size_changed`|页签栏厚度变化|
|`on_tab_font_changed`|页签字体变化|
|`on_tab_foreground_color_changed`|普通页签文字颜色变化|
|`on_tab_background_color_changed`|普通页签背景色变化|
|`on_selected_tab_foreground_color_changed`|选中页签文字颜色变化|
|`on_selected_tab_background_color_changed`|选中页签背景色变化|
|`on_page_added`|页面加入；数据包含`page/index/text`|
|`on_page_removed`|页面移出；数据包含`page/index`|
|`on_page_text_changed`|页签文字变化；数据包含`page/old/new`|

`page`事件字段为页面对象的数值标识，`index`从`0`开始。通过集合获得页面对象。

```python
from easyvr import label, rect, tabcontrol, tabpage

tabcontrol_main = tabcontrol("main_tab")
tabcontrol_main.rect = rect(20, 80, 560, 260)
tabpage_general = tabpage("general")
label_info = label("info")
label_info.rect = rect(20, 20, 300, 36)
label_info.text = "General settings"
tabpage_general.control_list.add(label_info)
tabcontrol_main.tabpage_list.add(tabpage_general, "General")
tabcontrol_main.selected_index = 0
```

### 4.7.window

继承`container_control`。构造：`window(name: str)`。窗口初始隐藏，`title`初始为`name`，`rect`初始为`rect(0, 0, 640, 360)`，`background_color`初始为`0x0D1624FF`。

`startup_position`枚举可从`easyvr`、`easyvr.control`、`easyvr.control.window`和`engine_interface_native`导入，成员为`none/center`。

center在首次获得有效头显姿态时居中，平面垂直于视线。距离为`max(1.2, max(physical_width, physical_height))`米，最小1.2m，大窗口自适应放远。启动定位只应用一次，后续隐藏和显示保留当前位姿。none使用配置位姿；模态窗口再置于父窗口前方，辅助输入窗口保持input_ui定位。

|属性|类型与初始值|读写及用途|
|---|---|---|
|`title`|`str = name`|读写；标题文字|
|`title_foreground_color`|`int = 0xFFFFFFFF`|读写；标题文字颜色|
|`title_background_color`|`int = 0x244565FF`|读写；标题栏背景色|
|`title_font`|`font("Segoe UI", 20)`|读写；标题字体|
|`icon`|`drawing_image \| None，默认原生图标`|读写；标题栏左侧图标，等比缩放并垂直居中；设为None时标题直接使用左侧空间|
|`window.get_default_icon() -> drawing_image`|静态方法，读取原生默认图标；赋给icon恢复默认值|
|`physical_scale`|`float = 1.0`|读写；逻辑像素物理尺寸的缩放倍数，须为正有限数；1倍时每逻辑像素为1毫米|
|`position`|`vec3()`|读写；窗口左上角相对于参考对象的位置偏移，单位为米|
|`rotation`|`vec3()`|读写；XYZ欧拉角，单位为度|
|`reference_object`|`str = "world"`|读写；跟踪参考对象，也可设为另一个`window`|
|`show_title_bar`|`bool = True`|读写；是否显示标题栏|
|`tracking_mode_set`|`set[str]`|读写；标题栏跟踪选择器中的模式集合，初始包含`world/body/left/right/head`|
|`show_close_button`|`bool = True`|读写；标题栏关闭按钮|
|`movable`|`bool = True`|读写；是否允许通过手柄移动和旋转|
|`resizable`|`bool = True`|读写；是否允许交互缩放|
|`startup_position`|`startup_position.center`|读写；接受枚举或`"none"/"center"`字符串。none使用初始位置和姿态；center首次显示时按头显姿态居中并朝向视线|
|`curvature_adjustable`|`bool = True`|读写；是否允许通过左下角入口调整曲率|
|`curvature_adjustable`|`bool = True`|读写；控制左下角曲率按钮的显示和交互，关闭时立即取消当前拖动及摇杆调整，重新启用后松开trigger再按可开始调整|

本表全部属性提供`get_属性名()/set_属性名(value, /)`，包括`get_position()/set_position()`、`get_rotation()/set_rotation()`、`get_reference_object()/set_reference_object()`和`get_physical_scale()/set_physical_scale()`。

`tracking_mode_set`赋值接受`set`或`frozenset`，元素使用五种跟踪模式字符串。空集合隐藏切换按钮。读取返回集合快照，需要添加模式时整体赋回。

|其他状态属性|读写及用途|
|---|---|
|`closed: bool`|只读；是否已关闭，初始为`False`|
|`loaded: bool`|只读；是否已经首次显示，初始为`False`；有`get_loaded() -> bool`|
|`dialog_active: bool`|只读；是否作为活动模态窗口显示|
|`dialog_result`|只读；模态结束结果，未赋值时为`None`|
|`physical_width: float`|只读；实际宽度，等于`rect.width * physical_scale / 1000`|
|`physical_height: float`|只读；实际高度，等于`rect.height * physical_scale / 1000`|
|`auxiliary: bool`|读写；是否为输入组件的辅助窗口，初始为`False`；通常在显示前配置|

上述状态属性中只有`loaded`额外绑定了同名getter；其余通过属性访问。

|签名|用途|
|---|---|
|`show() -> None`|显示普通窗口；首次显示触发加载事件|
|`hide() -> None`|隐藏窗口并取消相应交互；结束该窗口的活动模态状态|
|`activate() -> None`|请求激活该窗口|
|`show_dialog(owner: window) -> dialog_future`|显示模态窗口并返回完成对象；禁用直接父窗口，其它同会话窗口继续交互|
|`close(result = "cancel", force: bool = False) -> bool`|关闭窗口并设置结果；成功返回`True`，被关闭事件取消时返回`False`；`force=True`强制关闭|
|`set_size(width: int, height: int, /) -> None`|设置逻辑矩形宽高，须大于`0`|
|`reparent(reference: str \| window, keep_world: bool = True) -> None`|更换参考对象；默认尽量保持当前世界位姿|
|`get_world_transform() -> pose \| None`|读取当前可解析的世界位姿；跟踪参考不可用时可为`None`|

`get_world_transform()`返回窗口表面中心对应的世界位姿；`position`配置的是左上角偏移，两者的参考点不同。直接赋`reference_object`按新的参考系解释现有偏移；需要保持世界位置时用`reparent()`。参考窗口须属于同一应用、仍有效且不会形成参考循环。`show_dialog()`要求owner为同应用中可交互的其他窗口，待显示的对话框须尚未显示、尚未关闭，且未处于另一段模态显示中。

首次显示普通新窗口时，仅在未显式设置`physical_scale`时，从模态owner、参考窗口或当前输入窗口中确定来源并继承其缩放。显式设置的值优先，包括1.0；显示后可再次设置比例。相同倍率下，相同逻辑尺寸的控件具有相同物理尺寸；`set_size()`改变逻辑画布及对应的物理尺寸。

|参考对象|用途|
|---|---|
|`"world"`|位于引擎世界参考空间，用户移动或转头时保持空间位置|
|`"head"`|跟随头部位置和旋转|
|`"left"`|跟随左手控制器参考姿态|
|`"right"`|跟随右手控制器参考姿态|
|`"body"`|跟随经过颈部枢轴补偿的位置，保持校准时的朝向；转头可观察周围窗口|
|另一个`window`|相对于该窗口定位|

`startup_position = startup_position.none`且`position = vec3()`、`rotation = vec3()`时，世界模式窗口左上角位于初始正前方参考中心。`Ctrl+Alt+Pause`和`configuration.reset_body_center()`可重置Body中心；系统报告为`Ctrl+Alt+Break`时作用相同。`Ctrl+Pause`唤出引擎配置中的Desktop应用。

可移动窗口在World和Body模式支持侧握键单手抓取；双手分别抓住外围不同控制点时进行约束轴旋转。窗口前后两面均可显示及交互，背面文字为正面镜像。窗口逻辑尺寸足够大且启用移动时，外围控制环占用逻辑矩形内侧空间；布置子控件时可参考`get_content_top()`避开标题栏。

|事件|用途|
|---|---|
|`on_title_changed`|标题变化|
|`on_title_foreground_color_changed`|标题文字颜色变化|
|`on_title_background_color_changed`|标题栏背景色变化|
|`on_title_font_changed`|标题字体变化|
|`on_icon_changed`|标题图标对象改变或清空|
|`on_rotation_changed`|三维旋转变化|
|`on_reference_object_changed`|参考对象变化|
|`on_show_title_bar_changed`|标题栏显示开关变化|
|`on_tracking_mode_set_changed`|标题栏允许的模式集合变化|
|`on_show_close_button_changed`|关闭按钮开关变化|
|`on_movable_changed`|移动开关变化|
|`on_resizable_changed`|缩放开关变化|
|`on_startup_position_changed`|启动定位方式变化|
|`on_curvature_adjustable_changed`|曲率交互调整开关变化|
|`on_curvature_adjustable_changed`|曲率交互开关变化|
|`on_load`|第一次显示时加载，每个窗口一次|
|`on_shown`|从隐藏状态显示|
|`on_hidden`|隐藏|
|`on_closing`|关闭前询问；可写`event.data["cancel"] = True`取消普通关闭|
|`on_closed`|完成关闭；数据可包含关闭`reason`|
|`on_dialog_finished`|模态窗口结束；结果可从`dialog_result`或future读取|
|`on_render_failed`|绘制提交失败|
|`on_tracking_lost`|参考对象跟踪丢失|
|`on_tracking_restored`|参考对象跟踪恢复|
|`on_activated`|窗口激活|
|`on_deactivated`|窗口失去激活|
|`on_move_start`|移动或约束旋转开始|
|`on_move_end`|移动或约束旋转结束|
|`on_resize_start`|交互缩放开始|
|`on_resize_end`|交互缩放结束|

三维位置变化使用继承的`on_moved`，物理宽度变化使用继承的`on_size_changed`。窗口隐藏或关闭会取消抓取、指针捕获及关联输入界面。关闭后需要创建新窗口实例再次显示。

### 4.8.dialog_future

从`window.show_dialog()`获得，也可从`easyvr.client.dialog_future`导入类型。

|签名|用途|
|---|---|
|`is_done() -> bool`|查询模态是否结束|
|`wait_for(timeout_second: float, /) -> bool`|处理应用活动并等待至多指定秒数；完成为`True`，超时为`False`|
|`get_result()`|处理应用活动直到完成并返回结果|

这些方法在创建线程调用。等待期间仍处理UI事件；不要在相关事件回调中等待必须由该回调返回后才能完成的操作。`close("apply")`会使结果为字符串`"apply"`，也可使用其他可JSON转换的值。

## 5.集合接口

### 5.1.control_collection

通过容器的`control_list`获得。集合保持顺序，并支持按不可变`name`查找；名称查找使用映射，通常接近常数时间。集合本身由所属控件提供。

|签名或操作|返回值与用途|
|---|---|
|`add(item: control)`、`append(item: control)`|返回加入的原对象，追加到末尾|
|`insert(index: int, item: control)`|返回加入的原对象，在指定位置插入|
|`extend(item_list: Iterable[control], /) -> None`|依次追加；中途出错时已追加项保留|
|`remove(key: str \| int \| control, /) -> control`|按名称、下标或对象移出并返回对象|
|`pop(index: int = -1) -> control`|按下标移出，默认最后一项|
|`clear() -> None`|移出全部子控件|
|`get_control(key: str \| int, default = None)`|查询；不存在时返回默认值|
|`collection[key] -> control`|按名称或下标查询；缺失名称抛`KeyError`，越界抛`IndexError`|
|`del collection[key]`|按名称、下标或对象移出，返回值忽略|
|`get_index(key: str \| int \| control, /) -> int`|取得项目位置；整数参数会校验并转换为实际下标|
|`contains(key: str \| control, /) -> bool`、`key in collection`|按名称或对象身份检查|
|`get_size() -> int`、`len(collection)`|项目数量|
|`is_empty() -> bool`|是否为空|
|`get_item_list() -> list[control]`|对象引用的列表快照|
|`get_key_list() -> list[str]`|按集合顺序返回名称列表|
|`iter(collection)`|遍历当时的对象列表快照|

读取和删除允许负下标，`-1`表示末尾。插入时负下标先加当前长度，再限制在`0`至长度之间；大于末尾的位置追加到最后。切片和下标替换没有专门绑定。移出与`dispose()`用途不同：移出后仍可保留并使用对象，满足条件时可加入其他容器。

### 5.2.tabpage_collection

通过`tabcontrol.tabpage_list`获得。与`control_collection`使用一致的查询、删除、遍历和索引规则，但项目类型限定为`tabpage`，查询函数名为`get_page`。

|签名或操作|返回值与用途|
|---|---|
|`add(page: tabpage, text: str = "")`、`append(page: tabpage, text: str = "")`|返回页面，追加并保存页签文字|
|`insert(index: int, page: tabpage, text: str = "")`|返回页面，在指定位置插入|
|`extend(page_list: Iterable[tabpage], /) -> None`|依次追加，新增页签文字为空|
|`remove(key: str \| int \| tabpage, /) -> tabpage`|移出并返回页面|
|`pop(index: int = -1) -> tabpage`|移出并返回指定页面|
|`clear() -> None`|清空全部页面|
|`get_page(key: str \| int, default = None)`|查询页面，缺失时返回默认值|
|`collection[key] -> tabpage`、`del collection[key]`|查询或移出页面|
|`get_index(key: str \| int \| tabpage, /) -> int`|页面下标|
|`contains(key: str \| tabpage, /) -> bool`、`key in collection`|按名称或页面对象检查|
|`get_size() -> int`、`len(collection)`、`is_empty() -> bool`|数量及空状态|
|`get_item_list() -> list[tabpage]`|页面对象列表快照|
|`get_key_list() -> list[str]`|页面名称列表|
|`iter(collection)`|遍历页面快照|
|`get_text(key: str \| int \| tabpage, /) -> str`|读取对应页面的页签文字|
|`set_text(key: str \| int \| tabpage, text: str, /) -> None`|设置页签文字|

删除和插入页面后，选中页下标会按实际页面关系调整。同一集合名称唯一。

### 5.3.control_item_collection与item_collection

`control_item_collection`从`easyvr.control`导入，是原生`item_collection`类型的别名。通过`combobox.item_list`、`listbox.item_list`或`item_control.item_list`获得。内容为字符串，允许重复文本。

|签名或操作|返回值与用途|
|---|---|
|`add(value: str, /) -> None`、`append(value: str, /) -> None`|追加字符串|
|`insert(index: int, value: str, /) -> None`|插入；负下标及超出末尾的位置按集合插入规则处理|
|`extend(value_list: Iterable[str], /) -> None`|依次追加|
|`assign(value_list: list[str], /) -> None`|替换全部内容|
|`remove(value: str \| int, /) -> str`|移除第一个匹配字符串，或指定下标项，返回被移除文本|
|`pop(index: int = -1) -> str`|移除并返回指定项目|
|`clear() -> None`|清空|
|`get_item(index: int, /) -> str`、`collection[index]`|读取，支持负下标|
|`collection[index] = value`|替换指定文本|
|`del collection[index]`|移除指定项目|
|`get_index(value: str, /) -> int`|第一个匹配文本的下标；找不到时报错|
|`contains(value: str, /) -> bool`、`value in collection`|检查是否包含文本|
|`get_size() -> int`、`len(collection)`、`is_empty() -> bool`|数量及空状态|
|`get_item_list() -> list[str]`|返回文本列表快照|
|`iter(collection)`|遍历文本快照|

## 6.事件与属性容器

### 6.1.订阅方式与event_hook

控件的`on_xxx`成员提供`event_hook`，它是原生`event_container`的别名。事件容器通过对象获得；回调签名为`callback(event: event_data) -> None`。

```python
def button_ok_click(event):
    event.source.text = "Clicked"

button_ok.on_click += button_ok_click
button_ok.on_click -= button_ok_click
```

|签名或操作|用途|
|---|---|
|`add(callback) -> int`|追加回调并返回订阅token|
|`remove(callback_or_token) -> bool`|移除一个匹配回调或token；成功为`True`|
|`event += callback`|追加回调，保留同一个事件对象|
|`event -= callback_or_token`|移除回调或token，保留同一个事件对象|
|`clear() -> None`|移除全部回调|
|`is_empty() -> bool`|是否没有订阅|
|`bool(event) -> bool`|存在订阅时为`True`|

按注册顺序执行，同一回调可注册多次；每次移除只处理一个匹配订阅。token是订阅标识，与会话鉴权无关。输入组件的`on_state_changed/on_input`使用相同的订阅操作，回调参数分别为`input_ui_state`、`input_event`。

`event_source`从`easyvr.event`导入，是`control_base`的别名。控件事件的来源对象通过`event.source`获取。

### 6.2.event_data

事件回调提供的对象，不能直接无参构造。

|成员|用途|
|---|---|
|`source: control_base`|只读；事件来源对象|
|`name: str`|读写；事件名称，如`"click"`或`"text_changed"`|
|`data: property_container`|读写；事件参数，可赋属性容器或可转为字典的键值集合|

回调中修改`name/data`会反馈到当前事件处理链。`cancel/handled`等标记在适用事件的`data`中设置。异步保存事件时应复制自己需要的数据，而不是将它视为仍在进行的事件。

常见事件数据如下；访问可能缺失的字段使用`get_property(key, default)`。

|事件类别|常见字段及语义|
|---|---|
|属性改变|`property`属性名，`old/new`修改前后值|
|窗口关闭询问|`reason`关闭原因，`cancel=True`取消|
|指针及点击|`pointer/hand`为`"left"`或`"right"`；`left/top`是窗口逻辑坐标；`x/y`是相对当前控件左上角的坐标；`captured`表示该对象当前是否持有捕获。松开事件可含`cancelled`；离开或取消时坐标按当时可用的命中信息提供|
|键盘|`key`键名，`shift/ctrl/alt/meta`修饰键，`handled`处理标记|
|控制器|`hand`区分左右手；`trigger/grip`为按下状态；`joystick_x/joystick_y`为`0`至`255`连续值；`joystick_pressed`为摇杆按下；`primary`为X/A键，`secondary`为Y/B键|
|滚动|`pointer/hand`指示手别；`steps`为有符号滚动步数|
|容器改变|`control`或`page`对象数值标识，以及相关`index/text`|

事件对象的`name`描述SDK事件，输入组件对象的`event_type`描述转发的按键或文本事件；分别见各自接口。

### 6.3.property_container

从`engine_interface_native`导入。构造：`property_container(value_list = None)`。接受已有属性容器或可转为字典的键值集合；无参数时为空。

|签名或操作|用途|
|---|---|
|`len(value_list) -> int`|属性数量|
|`key in value_list -> bool`|是否存在属性|
|`value_list[key]`|读取值，缺失抛`KeyError`|
|`value_list[key] = value`|插入或替换|
|`del value_list[key]`|删除，缺失抛`KeyError`|
|`get_property(key: str, default = None)`|读取值，缺失时返回默认值|
|`get_key_list() -> list[str]`|键列表快照|
|`get_value_list() -> list`|值列表快照|
|`get_item_list() -> list[tuple[str, object]]`|键值对列表快照|
|`iter(value_list)`|遍历键快照|
|`clear() -> None`|清空|
|`update(incoming, /) -> None`|合并属性容器或可转为字典的输入，覆盖同名属性|

键使用`str`。支持的值包括`None/bool/str/int/float`、`font/rect/vec3/color`、`tab_position/startup_position`、跟踪模式集合、字符串序列和数值序列。普通整数按符号转换为有符号或无符号64位整数；`color`转换为32位无符号颜色。序列按内容转换为字符串、整数或浮点列表；空序列按字符串列表处理。`set/frozenset`用于跟踪模式集合。任意嵌套字典及任意Python对象不属于此属性值类型。

`get_property_container()`取得的矩形是值快照；修改它后需要`set_property_container()`才能写回控件。需要直接修改控件矩形时用`control.rect`。

```python
from engine_interface_native import property_container

property_map = property_container()
property_map["text"] = "Hello"
property_map["enabled"] = True
button_ok.set_property_container(property_map)
```

## 7.绘图与自定义控件

### 7.1.drawing_context与render_context

`drawing_context`从`easyvr`或`easyvr.client.drawing_context`导入；`render_context`从`easyvr.render`导入，两者是同一类型。上下文由`render(context)`和`render_overlay(context)`提供，仅在该次绘制调用中有效；回调返回后继续使用会报对象失效错误。

绘图矩形使用四个浮点数的序列`(left, top, width, height)`。`context.rectangle`是当前控件在绘制画布中的矩形，绘图坐标使用同一画布参考系；画控件局部内容时，将局部偏移加到返回的`left/top`。

|属性或签名|用途|
|---|---|
|`rectangle: tuple[float, float, float, float]`|只读；当前owner的绘图矩形|
|`owner: control`|只读；当前绘制的控件|
|`get_rectangle(owner: control, /) -> tuple[float, float, float, float]`|获取指定控件的绘图矩形|
|`fill(rectangle, color: int, /) -> None`|填充矩形|
|`outline(rectangle, value: int, thickness: float = 1.0) -> None`|绘制矩形边框，`value`为颜色|
|`draw_line(x1: float, y1: float, x2: float, y2: float, value: int, thickness: float = 1.0) -> None`|绘制线段|
|`fill_ellipse(center_x: float, center_y: float, radius_x: float, radius_y: float, color: int) -> None`|填充椭圆|
|`outline_ellipse(center_x: float, center_y: float, radius_x: float, radius_y: float, color: int, thickness: float = 1.0) -> None`|绘制椭圆边框|
|`fill_circle(center_x: float, center_y: float, radius: float, color: int) -> None`|填充圆|
|`draw_circle(center_x: float, center_y: float, radius: float, color: int, thickness: float = 1.0) -> None`|绘制圆边框|
|`fill_rounded_rectangle(rectangle, radius_x: float, radius_y: float, color: int) -> None`|填充圆角矩形|
|`outline_rounded_rectangle(rectangle, radius_x: float, radius_y: float, color: int, thickness: float = 1.0) -> None`|绘制圆角矩形边框|
|`draw_text(text: str, style: font, rectangle, value: int, center: bool = False) -> None`|绘制文字，`value`为颜色，`center=True`居中|
|`measure(text: str, font: font, /) -> float`|测量文字宽度|
|`draw_image(image: drawing_image, rectangle, opacity: float = 1.0) -> None`|将图像绘制到目标矩形|
|`fill_path(path: drawing_path, color: int) -> None`|填充路径|
|`outline_path(path: drawing_path, color: int, thickness: float = 1.0) -> None`|绘制路径轮廓|
|`push_clip(rectangle, /) -> None`|压入裁剪矩形；与已有裁剪共同限制后续绘图|
|`pop_clip() -> None`|恢复上一层裁剪，须与压入匹配|
|`get_inset_rectangle(padding: float, right_padding: float \| None = None) -> tuple[float, float, float, float]`|返回当前控件左右内缩后的矩形；右侧省略时与左侧相同|
|`draw_control(owner: control, highlight: bool = True) -> None`|绘制通用控件背景和边框；`highlight`控制悬停、焦点样式|
|`get_foreground(owner: text_control, /) -> int`|获取考虑可用状态后的文字颜色|

坐标须为有限数。宽高、半径不能为负；线宽须大于`0`；图像透明度范围为`0.0`至`1.0`。绘图颜色使用`0xRRGGBBAA`整数。裁剪只约束后续绘制，不更改控件矩形。

### 7.2.drawing_path

构造：`drawing_path()`。默认填充规则为`drawing_fill_rule.even_odd`。

|签名或属性|用途|
|---|---|
|`fill_rule: drawing_fill_rule`|读写填充规则|
|`get_fill_rule() -> drawing_fill_rule`|读取填充规则|
|`set_fill_rule(fill_rule: drawing_fill_rule) -> None`|设置填充规则|
|`get_segment_list() -> list[drawing_path_segment]`|返回路径段快照|
|`clear() -> None`|清空路径段|
|`move_to(x: float, y: float) -> drawing_path`|移动到新子路径起点|
|`line_to(x: float, y: float) -> drawing_path`|添加直线|
|`quadratic_to(control_x: float, control_y: float, end_x: float, end_y: float) -> drawing_path`|添加二次贝塞尔曲线|
|`cubic_to(control1_x: float, control1_y: float, control2_x: float, control2_y: float, end_x: float, end_y: float) -> drawing_path`|添加三次贝塞尔曲线|
|`arc_to(end_x: float, end_y: float, radius_x: float, radius_y: float, rotation_degree: float = 0.0, clockwise: bool = True, large_arc: bool = False) -> drawing_path`|添加到指定终点的椭圆弧；指定半径、椭圆旋转角、方向及是否取大弧|
|`close() -> drawing_path`|闭合当前子路径|

路径添加方法和`close()`返回当前路径，支持链式调用。每个子路径从`move_to()`开始；空路径或刚刚闭合之后，需要先`move_to()`再追加其他路径段。坐标须为有限数，圆弧半径不能为负。`clear()`清除路径段并保留填充规则。`drawing_fill_rule`枚举包含`even_odd`奇偶填充、`non_zero`非零绕数填充。

`drawing_path_segment`从`engine_interface_native`取得类型，实例由`get_segment_list()`提供，公开只读字段为：

|字段|用途|
|---|---|
|`operation: drawing_path_operation`|`move/line/quadratic/cubic/arc/close`之一|
|`value_list: list[float]`|固定六个数值槽；`move/line`使用`x,y`；`quadratic`使用控制点与终点四个值；`cubic`使用两个控制点与终点六个值；`arc`使用终点、半径和旋转角前五个值|
|`clockwise: bool`|圆弧是否顺时针|
|`large_arc: bool`|圆弧是否选择大弧|

### 7.3.drawing_image

构造：`drawing_image(width: int, height: int, pixel_data)`。

`pixel_data`接受连续、每项为单字节的只读或可读缓冲区，例如`bytes/bytearray/memoryview`。图像逐行排列，每个像素依次为R、G、B、A四个字节；长度必须恰好为`width * height * 4`。宽高须大于`0`。

|成员|用途|
|---|---|
|`width: int`、`get_width() -> int`|只读像素宽度|
|`height: int`、`get_height() -> int`|只读像素高度|
|`get_pixel_data() -> bytes`|返回像素字节副本|
|`load_file(path: str) -> drawing_image`|静态方法，加载系统支持的图像文件，ICO选取最大图像帧|
|`load_memory(data: bytes) -> drawing_image`|静态方法，从完整编码图像字节加载|
|`load_ico(data: bytes) -> drawing_image`|静态方法，检查ICO文件头并从内存加载图标|
|`encode_ico() -> bytes`|保留RGBA像素，无损生成PNG单图ICO；宽高各为1～256像素|

### 7.4.派生控件的扩展点

可覆盖的方法如下；继承内置行为时调用`super()`。应用自己的普通成员可直接保存在Python对象上。

|覆盖签名|职责|
|---|---|
|`render(self, context)`|绘制主体|
|`render_overlay(self, context)`|绘制弹出层|
|`is_focusable(self) -> bool`|定义是否参与焦点导航|
|`get_content_top(self) -> float`|定义内容顶部偏移|
|`process_input(self, event)`|处理输入，按适用事件的规则设置`event.data["handled"]`|
|`get_property_container(self, destination)`|在目标属性容器中加入本层属性，同时调用基类填充继承属性|
|`set_property_container(self, value_list)`|处理本层可写属性，并调用基类处理继承属性|

容器派生类还可覆盖`get_child_list()`、`get_active_child_list()`、`is_child_active(child)`和`get_managed_child_rectangle(child, rectangle)`。前两者返回控件列表，`is_child_active()`返回`bool`；`get_managed_child_rectangle()`接收`rect`并返回管理后的`rect`或`None`。后两个是容器的虚方法扩展钩子，通过覆盖参与框架调用。

```python
from easyvr import control

class meter_control(control):
    def __init__(self, name):
        super().__init__(name)
        self.value = 0.5

    def render(self, context):
        left, top, width, height = context.rectangle
        context.fill((left, top, width, height), self.background_color)
        context.fill((left, top, width * self.value, height), 0x30B080FF)

    def set_value(self, value):
        self.value = max(0.0, min(1.0, value))
        self.invalidate()
```

## 8.应用循环、连接与输入界面

### 8.1.运行函数

|签名|用途|
|---|---|
|`run(session_name: str) -> None`|以`session_name`为会话名称运行普通窗口应用循环；没有已加载且未关闭的窗口，或运行环境停止时返回|
|`set_session_name(session_name: str) -> None`|登记会话名称，必填且为非空字符串；`run(session_name)`已包含这一步，独立主循环在首次`pump()`之前调用|
|`pump() -> None`|处理一次待处理的应用活动并提交更新；用于接入其他主循环|
|`show_input_ui(window: window, rectangle: rect \| Sequence[int], completion = None) -> None`|为关联窗口开启输入界面；矩形顺序为`left, top, width, height`|
|`hide_input_ui(completion = None) -> None`|请求收起当前输入界面，完成排空后结束旧输入路径|

会话名称标识引擎应用列表中的本程序，也是窗口归属的跟踪依据。名称必填且为非空字符串；连接建立后名称固定，再次传入不同的名称会抛出异常。未显式命名时，SDK使用可执行文件名作为会话名称。

输入矩形使用窗口逻辑坐标，表示文本编辑区域。关联窗口须为当前可交互的普通应用窗口；layout/IME会话及辅助窗口不能开启应用输入区。`completion`为`Callable[[dict], None]`或`None`，接收服务响应；请求发出后需要继续运行应用循环才会处理完成通知。响应中的`ok`表示成功或失败，结果在`value`或`error`中。已显示的窗口即使隐藏也仍可使`run(session_name)`继续运行；应用结束时关闭窗口。

可编辑文本控件的焦点变化会由控件框架协调输入界面；应用需要自定义输入区域时使用上述函数。引擎按当前窗口路由键盘，窗口内部焦点由控件框架分发。`Pause`切换物理键盘拦截模式，只有编辑区需要显示虚拟键盘和IME界面。

激活编辑控件后，输入区下方的辅助输入条显示语言、IME名称和“输入法切换”按钮。点击按钮后先收起输入界面，再打开模态选择对话框：layout列表独立选择，语言列表用于过滤IME列表。对话框保留各语言的暂选，点击底部“确定”应用，取消时丢弃，关闭后返回原编辑控件。实体键盘模式且存在有效当前窗口时，`Alt+Shift`切换语言并恢复该语言上次使用的IME，`Ctrl+Shift`在当前语言内切换IME。

### 8.2.本地与远程连接

使用窗口或配置接口时按需建立连接。本地应用通过本地发现信息连接引擎。远程连接参数由启动命令行提供，Python API沿用同一组参数：

|参数|用途|
|---|---|
|`--easyvr-host=值`|主机名、IPv4或裸IPv6地址|
|`--easyvr-port=值`|端口，省略为`49537`|
|`--easyvr-access-credential=值`|接入凭据|
|`--easyvr-public-key-fingerprint=值`|服务端公钥SHA-256指纹|

使用`--name=value`形式；与应用自身参数放在同一条命令行。出现任一远程参数即按远程方式校验，主机、凭据及指纹必填，参数不能重复或为空；端口范围为`1`至`65535`。例如：

```cmd
python my_vr_app.py --easyvr-host=192.0.2.10 --easyvr-port=49537 --easyvr-access-credential="my credential" --easyvr-public-key-fingerprint=0000000000000000000000000000000000000000000000000000000000000000
```

连接与证书验证失败通过异常报告。应用层使用窗口、绘图及输入接口即可；完整消息字段定义见`repo/docs/engine.md`。

### 8.3.应用列表与结束

清单读取与进程启动在调用进程所在机器上完成，因此应用与引擎可以位于不同机器；单实例由应用自身实现。应用管理快照包含经验证的引擎本机会话及其窗口，包含Desktop，过滤输入组件。查询和结束操作要求经验证的引擎本机会话，Desktop和输入组件受结束操作保护。

|签名|用途|
|---|---|
|`launch_application(manifest_path: str, extra_argument_list: Sequence[str] \| None = None) -> int`|读取`.easyvr`清单并在本机启动该应用，返回新进程PID；`extra_argument_list`追加到清单声明的参数之后。清单缺失或启动失败抛出异常|
|`get_application_snapshot_list() -> list[application_snapshot]`|查询引擎返回的会话快照列表|
|`terminate_application(session_id: int) -> bool`|结束目标会话对应的进程，返回引擎给出的操作结果|
|`close_application_window(session_id: int, window_id: int) -> bool`|请求目标会话正常关闭指定窗口，返回事件是否送达|

#### `application_snapshot`

|属性|用途|
|---|---|
|`session_id: int`|引擎分配的会话标识|
|`process_id: int`|会话对应的进程号|
|`name: str`|会话名称|
|`window_list: list[application_window]`|该会话登记的窗口列表|
|`memory_bytes: int`|进程内存占用字节数|
|`cpu_percent: float`|进程CPU占用百分比|
|`gpu_percent: float`|进程GPU占用百分比|

#### `application_window`

|属性|用途|
|---|---|
|`id: int`|窗口标识|
|`name: str`|创建窗口时提供的应用内窗口名称|
|`title: str`|窗口标题栏文本|
|`visible: bool`|窗口当前是否可见|

### 8.4.焦点与Tab

默认按钮、文本框、组合框和列表可获得焦点；普通容器和标签通常不参与Tab导航。导航跳过隐藏、禁用及非活动页面中的控件。正数`tab_index`先按数值升序排列，随后排列`tab_index = 0`的自动项目；相同索引按窗口绝对逻辑坐标的`top`升序、再按`left`升序排列，位置也相同时保持遍历顺序。因此自动导航按从上到下的行序，在同一高度从左到右。反向导航使用`Shift+Tab`，到达边界后循环。

文本框切换焦点后，相应输入区域也会更新；切换当前窗口时收起之前的输入界面。自定义控件通过`is_focusable()`参与焦点导航，通过`process_input()`或`on_key_down/on_key_up`处理按键。

## 9.引擎配置

`engine_configuration()`可创建配置接口对象，顶层`configuration`是共享配置接口实例。配置反映当前引擎值，读取和写入可能与服务交互。

|属性或签名|用途|
|---|---|
|`laser_position_offset: vec3`|读写激光起点位置偏移，初始各轴为`0.0`|
|`laser_rotation_offset: vec3`|读写激光三轴角度偏移，初始各轴为`0.0`，单位为度|
|`reset_body_center() -> bool`|按当前头部姿态重置Body中心，返回操作结果|
|`get_input_provider_list() -> list[provider_info]`|读取已配置及动态注册的输入组件列表|
|`start_input_provider(id: int) -> bool`|尝试启动指定组件，返回启动请求结果|
|`select_input_provider(id: int, completion = None, default_provider: bool = False) -> None`|切换同角色的当前组件；完成回调接收服务响应字典|

配置类的这两个偏移属性只提供属性读写入口，没有单独导出`get_laser_position_offset()`等方法。

## 10.独立layout与IME应用

### 10.1.枚举与组件信息

|类型|枚举成员|
|---|---|
|`input_role`|`layout`虚拟键盘布局、`ime`输入法|
|`input_provider_state`|`stopped`未启动、`starting`启动中、`running`运行中|

`provider_info()`可构造默认记录，字段只读：

|字段|类型与默认值|用途|
|---|---|---|
|`id`|`int = 0`|引擎中的组件标识|
|`name`|`str = ""`|显示名称|
|`language`|`str = "en"`|IME语言代码，常用zh/en/ja，也支持其它非空代码；layout记录沿用默认值|
|`role`|`input_role.ime`|组件角色|
|`state`|`input_provider_state.stopped`|启动状态|
|`configured`|`bool = False`|是否来自持久配置|
|`active`|`bool = False`|是否为查询会话当前选择的组件|
|`default_provider`|`bool = False`|是否为持久默认IME|
|`process_id`|`int = 0`|组件进程ID|
|`error`|`str = ""`|组件最近的错误信息|

列表记录是快照。配置组件退出后保留记录并变为未启动；动态注册且未写入配置的组件退出后从列表移除。

IME的language用于语言分组，layout的协议记录省略该字段。Python的provider_info.language为只读字符串；选择某个IME同时确定当前输入语言。

### 10.2.input_ui_state

构造：`input_ui_state()`。

|读写字段|默认值与用途|
|---|---|
|`active: bool`|`False`；组件是否处于当前活动输入路径|
|`physical: bool`|`False`；当前是否为物理键盘模式|
|`rectangle: tuple[float, float, float, float] \| None`|`None`；当前组件辅助窗口的定位矩形，顺序为`left/top/width/height`|

物理键盘模式下布局界面收起，layout状态的`rectangle`可为`None`。IME根据状态决定是否显示自己的提示窗口；英文空壳IME可以完全没有界面。

### 10.3.input_event

构造：`input_event()`。字段可写：

|字段|默认值与用途|
|---|---|
|`event_type: str`|`""`；按键事件使用`"key_down"/"key_up"`，文本提交使用`"ime_submit"`|
|`key: str`|`""`；逻辑键名|
|`text: str`|`""`；与当前输入有关的文本|
|`shift: bool`|`False`；Shift状态|
|`ctrl: bool`|`False`；Ctrl状态|
|`alt: bool`|`False`；Alt状态|
|`meta: bool`|`False`；Windows/Meta键状态|
|`handled: bool`|`False`；IME将其设为`True`以消费事件|
|`data: property_container`|空容器；附加数据，也可整体赋值为可转成属性容器的键值集合|

### 10.4.input_provider

构造：`input_provider()`。普通应用可以查询组件，layout和IME应用则创建组件对象并注册。建议派生此类覆盖处理函数。

|属性|用途|
|---|---|
|`provider_list: list[provider_info]`|只读；组件最近收到的列表快照|
|`role: input_role`|只读；当前注册角色，未注册时初始为`ime`|
|`state: input_ui_state`|只读入口；返回状态副本，修改该副本不会更新引擎|
|`active: bool`|只读；当前状态的`active`|
|`physical: bool`|只读；当前状态的`physical`|

|签名|用途|
|---|---|
|`register_provider(role: input_role = input_role.ime, default_provider: bool = False, name: str = "", language: str = "en") -> None`|发起组件注册；后续应用循环处理注册结果，`default_provider`表示申请成为默认组件。language仅用于IME，须为非空语言代码，默认en|
|`get_provider_list() -> list[provider_info]`|读取组件列表副本|
|`get_role() -> input_role`|读取角色|
|`get_state() -> input_ui_state`|读取状态副本|
|`send_event(event: input_event \| dict, /) -> None`|向当前输入路径发送事件|
|`send_key(key: str, down: bool = True, shift: bool = False, ctrl: bool = False, alt: bool = False, meta: bool = False) -> None`|发送按键，`down=True`为按下，`False`为松开|
|`commit_text(text: str, /) -> None`|IME提交最终文本；layout调用会报角色错误|
|`begin_input_task() -> None`|登记一个尚未完成的输入异步任务|
|`finish_input_task() -> None`|完成一个已登记任务；必须与开始配对|
|`get_draining() -> bool`|查询是否正在排空旧输入路径|
|`run() -> None`|运行输入组件循环；未注册时按默认IME角色发起注册|
|`input_provider.dispatch_message(message: dict, /) -> bool`|将收到的服务消息交给当前组件；已识别或处理返回`True`|
|`process_state(state: input_ui_state, /) -> None`|可覆盖；处理活动路径、模式和定位变化|
|`process_input(event: input_event, /) -> None`|可覆盖；处理IME收到的键盘输入|
|`process_drain() -> None`|可覆盖；完成排空所需的应用工作|

注册后的会话固定为layout或IME角色；组件创建的窗口须设`auxiliary = True`。这些窗口用于键盘、候选或提示界面。普通应用通过`show_input_ui()`开启输入区。

输入状态回调先执行`process_state()`，再触发`on_state_changed`。IME按键先执行`process_input()`，再触发`on_input`；最终`handled=False`时按键会继续转发到应用，`handled=True`时由IME消费。提交文本用`commit_text()`。layout发送按键给IME，再由IME处理或转发。IME候选和组合状态由IME应用自行维护。

|事件|回调签名与用途|
|---|---|
|`on_state_changed`|`callback(state: input_ui_state) -> None`，输入路径状态变化|
|`on_input`|`callback(event: input_event) -> None`，IME收到按键；可修改`handled`|

停用、切换和收起输入界面时，组件收到排空通知。异步任务应提前用`begin_input_task()`登记，输出提交后用`finish_input_task()`完成；排空期间等待旧任务和待发结果完成，之后由组件接口完成确认。`process_drain()`适合结束自己的缓冲工作。未注册、未激活或已完成排空确认后的发送不会进入有效输入路径。

```python
from easyvr import input_provider, input_role

class english_ime(input_provider):
    def process_input(self, event):
        if (event.event_type == "key_down") and event.text and (not event.ctrl) and (not event.alt) and (not event.meta):
            self.commit_text(event.text)
            event.handled = True

ime_english = english_ime()
ime_english.register_provider(input_role.ime, name = "EasyVR English", language = "en")
ime_english.run()
```

该示例仅演示处理与转发接口。实际应用应结合对应键的按下、松开和修饰状态保持事件配对，并按所需键盘布局决定文本映射。

## 11.语言和异常

|签名|用途|
|---|---|
|`get_error_language() -> str`|读取当前错误提示语言|
|`select_error_language(language: str, /) -> None`|切换提示语言，支持中文、英文、日文对应代码`zh/en/ja`|
|`get_localized_error(key: str, *argument_list) -> str`|按语言键取得提示文字；格式参数转换为字符串|
|`create_language_error(type, key: str, *argument_list) -> BaseException`|创建指定异常类型的实例并附加诊断字段；调用者使用`raise`抛出|

前两个函数从`easyvr`或`easyvr.common.error`导入，后两个从`easyvr.common.error`导入。初始语言按系统首选语言选择；语言包提供的文本和实际存在的语言键决定具体提示。

原生参数、运行、请求错误分别映射到适用的`ValueError/RuntimeError`；绑定还会按场景产生`TypeError/KeyError/IndexError/AttributeError`等Python异常。具有语言诊断的异常实例公开以下附加属性：

|属性|用途|
|---|---|
|`language_key: str`|语言包错误键|
|`argument_list: list[str]`|格式参数|
|`file: str`|诊断来源文件|
|`line: int`|行号|
|`column: int`|列号|
|`function: str`|函数名称|
|`condition: str`|失败条件|

异常文字采用单行`文件:行号:列号: error: 条件 [错误键] 说明`形式；可用信息按实际诊断填充。普通Python异常未必具有这些附加字段，通用错误处理可用`getattr(error, "language_key", None)`读取。

## 12.原生扩展补充入口

本节列出`engine_interface_native`中已公开、但没有顶层`easyvr`便捷导出的其他函数。需要自行记录绘图、测量文本或接入消息时使用。

|签名|用途|
|---|---|
|`record_window(window: window, /) -> list[dict]`|记录窗口当前绘图节点；每项包含`node`及`command_list`|
|`shutdown() -> None`|关闭当前应用运行环境及连接；Python退出时也会调用|
|`get_preferred_language() -> str`|读取系统首选界面语言|
|`measure_text(text: str, family: str, size: int, bold: bool, italic: bool, /) -> float`|独立测量指定字体的文字宽度，参数均必填|
|`get_text_index(text: str, family: str, size: int, bold: bool, italic: bool, position: float, /) -> int`|按文字横向位置取得码点索引|
|`get_grapheme_boundary_list(text: str, /) -> list[int]`|取得用于光标与删除的文本边界索引|
|`encode_drawing_list(command_list, /) -> list[dict]`|把下表的紧凑调用记录转换为绘图命令对象列表|
|`encode_present_json(window_list, session: int, token: str, id: int, /) -> bytes`|把窗口批量提交数据和会话标识编码为JSON消息体字节，不包含传输长度头|

`encode_drawing_list()`接收由`list`或`tuple`组成的命令序列，每条命令也是`list`或`tuple`。操作码和各位置参数如下。`left/top/width/height`及曲线坐标为数值，颜色为32位RGBA整数，文字大小为无符号整数。

|操作码|命令序列|
|---|---|
|`0`矩形填充|`(0, left, top, width, height, color)`|
|`1`矩形轮廓|`(1, left, top, width, height, color, thickness)`|
|`2`线段|`(2, x1, y1, x2, y2, color, thickness)`|
|`3`文字|`(3, left, top, width, height, color, center, text, family, size, bold, italic)`|
|`4`压入裁剪|`(4, left, top, width, height)`|
|`5`弹出裁剪|`(5,)`|
|`6`椭圆填充|`(6, center_x, center_y, radius_x, radius_y, color)`|
|`7`椭圆轮廓|`(7, center_x, center_y, radius_x, radius_y, color, thickness)`|
|`8`圆角矩形填充|`(8, left, top, width, height, radius_x, radius_y, color)`|
|`9`圆角矩形轮廓|`(9, left, top, width, height, radius_x, radius_y, color, thickness)`|
|`10`图像|`(10, left, top, width, height, image_width, image_height, pixel_data, opacity)`|
|`11`路径填充|`(11, path, color)`|
|`12`路径轮廓|`(12, path, color, thickness)`|

圆使用两个相同半径的椭圆记录表达。常规自定义控件优先使用`drawing_context`的具名方法。

## 13.公开类型别名索引

|名称|同一类型的另一入口|取得方式|
|---|---|---|
|`event_hook`|`engine_interface_native.event_container`|`easyvr.event`或具体控件事件|
|`event_source`|`control_base`|`easyvr.event`或`event.source`|
|`control_item_collection`|`engine_interface_native.item_collection`|`easyvr.control`或项目控件的`item_list`|
|`render_context`|`drawing_context`|`easyvr.render`或绘图回调参数|
|`input_ui_state_event`|状态事件容器类型|`engine_interface_native`；由`input_provider.on_state_changed`提供实例|
|`input_event_signal`|按键事件容器类型|`engine_interface_native`；由`input_provider.on_input`提供实例|

这些别名与对应原生类型共享身份、成员及使用规则。第三方`pybind11`辅助类型和模块私有名称不是应用控件接口。

## 14.注册属性访问方法完整索引

下表逐项列出动态注册的方法名。每个getter返回对应属性章节中的类型与值；每个setter接收同类型的`value`并返回`None`。`item_list`的getter返回`list[str]`快照，setter接受字符串列表。派生类同时继承祖先表中的方法。

|定义层级|属性|getter|setter|
|---|---|---|---|
|`control`|`rect`|`get_rect()`|`set_rect(value, /)`|
|`control`|`background_color`|`get_background_color()`|`set_background_color(value, /)`|
|`control`|`visible`|`get_visible()`|`set_visible(value, /)`|
|`control`|`enabled`|`get_enabled()`|`set_enabled(value, /)`|
|`control`|`tab_index`|`get_tab_index()`|`set_tab_index(value, /)`|
|`text_control`|`foreground_color`|`get_foreground_color()`|`set_foreground_color(value, /)`|
|`text_control`|`font`|`get_font()`|`set_font(value, /)`|
|`item_control`|`item_list`|`get_item_list()`|`set_item_list(value, /)`|
|`item_control`|`selected_index`|`get_selected_index()`|`set_selected_index(value, /)`|
|`item_control`|`selected_item`|`get_selected_item()`|只读|
|`item_control`|`scroll_offset`|`get_scroll_offset()`|`set_scroll_offset(value, /)`|
|`item_control`|`row_height`|`get_row_height()`|`set_row_height(value, /)`|
|`label`|`text`|`get_text()`|`set_text(value, /)`|
|`button`|`text`|`get_text()`|`set_text(value, /)`|
|`textbox`|`multiline`|`get_multiline()`|`set_multiline(value, /)`|
|`textbox`|`max_length`|`get_max_length()`|`set_max_length(value, /)`|
|`textbox`|`charset`|`get_charset()`|`set_charset(value, /)`|
|`textbox`|`text`|`get_text()`|`set_text(value, /)`|
|`textbox`|`read_only`|`get_read_only()`|`set_read_only(value, /)`|
|`textbox`|`horizontal_scrollbar_visible`|`get_horizontal_scrollbar_visible()`|`set_horizontal_scrollbar_visible(value, /)`|
|`textbox`|`vertical_scrollbar_visible`|`get_vertical_scrollbar_visible()`|`set_vertical_scrollbar_visible(value, /)`|
|`textbox`|`selection_start`|`get_selection_start()`|`set_selection_start(value, /)`|
|`textbox`|`selection_length`|`get_selection_length()`|`set_selection_length(value, /)`|
|`textbox`|`selection_anchor`|`get_selection_anchor()`|只读|
|`textbox`|`selection_active`|`get_selection_active()`|只读|
|`textbox`|`selected_text`|`get_selected_text()`|只读|
|`combobox`|`editable`|`get_editable()`|`set_editable(value, /)`|
|`combobox`|`text`|`get_text()`|`set_text(value, /)`|
|`tabcontrol`|`selected_index`|`get_selected_index()`|`set_selected_index(value, /)`|
|`tabcontrol`|`tab_position`|`get_tab_position()`|`set_tab_position(value, /)`|
|`tabcontrol`|`tab_size`|`get_tab_size()`|`set_tab_size(value, /)`|
|`tabcontrol`|`tab_font`|`get_tab_font()`|`set_tab_font(value, /)`|
|`tabcontrol`|`tab_foreground_color`|`get_tab_foreground_color()`|`set_tab_foreground_color(value, /)`|
|`tabcontrol`|`tab_background_color`|`get_tab_background_color()`|`set_tab_background_color(value, /)`|
|`tabcontrol`|`selected_tab_foreground_color`|`get_selected_tab_foreground_color()`|`set_selected_tab_foreground_color(value, /)`|
|`tabcontrol`|`selected_tab_background_color`|`get_selected_tab_background_color()`|`set_selected_tab_background_color(value, /)`|
|`window`|`title`|`get_title()`|`set_title(value, /)`|
|`window`|`title_foreground_color`|`get_title_foreground_color()`|`set_title_foreground_color(value, /)`|
|`window`|`title_background_color`|`get_title_background_color()`|`set_title_background_color(value, /)`|
|`window`|`title_font`|`get_title_font()`|`set_title_font(value, /)`|
|`window`|`icon`|`get_icon()`|`set_icon(value, /)`|
|`window`|`physical_scale`|`get_physical_scale()`|`set_physical_scale(value, /)`|
|`window`|`position`|`get_position()`|`set_position(value, /)`|
|`window`|`rotation`|`get_rotation()`|`set_rotation(value, /)`|
|`window`|`reference_object`|`get_reference_object()`|`set_reference_object(value, /)`|
|`window`|`show_title_bar`|`get_show_title_bar()`|`set_show_title_bar(value, /)`|
|`window`|`tracking_mode_set`|`get_tracking_mode_set()`|`set_tracking_mode_set(value, /)`|
|`window`|`show_close_button`|`get_show_close_button()`|`set_show_close_button(value, /)`|
|`window`|`movable`|`get_movable()`|`set_movable(value, /)`|
|`window`|`resizable`|`get_resizable()`|`set_resizable(value, /)`|
|`window`|`curvature_adjustable`|`get_curvature_adjustable()`|`set_curvature_adjustable(value, /)`|

## 15.Python运算符协议索引

|协议方法|使用入口|
|---|---|
|`__eq__`|`vec3/font/rect/color`的`==`|
|`__add__`、`__sub__`|向量加减|
|`__mul__`、`__rmul__`|向量与标量相乘；四元数、位姿组合|
|`__matmul__`|位姿的`@`组合|
|`__int__`、`__index__`、`__str__`|颜色的整数、索引整数、文本转换|
|`__len__`、`__contains__`、`__getitem__`、`__delitem__`、`__iter__`|集合及属性容器的长度、包含、索引、删除和遍历|
|`__setitem__`|字符串项目集合和属性容器的下标赋值|
|`__iadd__`、`__isub__`、`__bool__`|事件容器的追加、移除及有无订阅检查|

## 标准对话框

从`easyvr`或`easyvr.dialog`导入下列接口。各对话框构造函数只接收`name: str`，继承window的属性和事件。调用`show_dialog(owner)`返回dialog_future，继续执行应用主循环，通过`on_closed += callback`读取结果。应用持有对话框直到关闭。模态窗口只禁用直接父窗口；其它同会话窗口继续交互。标准对话框使用父窗口的physical_scale，并在World中置于前方，可独立拖动。

### `color_dialog`

```python
dialog = color_dialog("choose_color")
dialog.color = 0x4080C0FF
dialog.show_dialog(owner)
```

|接口|用途|
|---|---|
|`color_dialog(name: str)`|创建二维色域、色相／透明度条、RGB与HSB／HSV数值编辑和新旧颜色预览对话框|
|`color: int`|读写32位无符号`0xRRGGBBAA`颜色|
|`default_color: int`|读写默认值按钮的目标颜色，初始为`0xFFFFFFFF`；设置时保持当前颜色不变|
|`get_default_color() -> int`|读取默认颜色|
|`set_default_color(value: int)`|指定调用属性的默认颜色|
|`accepted: bool`|只读，确定为True，取消或关闭为False|
|`show_dialog(owner: window) -> dialog_future`|记录初始颜色并显示对话框|

确定后的`dialog_result`为`"ok"`，颜色保留；取消为`"cancel"`并恢复初始颜色。可在`on_closed`读取accepted和color。默认值按钮仅改变当前待选颜色，确定后由调用者提交。色相范围0～360°，饱和度和亮度范围0～100%；RGB与HSB模式切换保留颜色及alpha。激光按住色域／通道条时连续选色，透明度由棋盘预览。

### `font_dialog`

从`easyvr`或`easyvr.dialog`导入，类型位于`easyvr.dialog.font_dialog`。界面包含可输入的系统字体名称、已安装字体列表、整数字号、粗体和斜体以及实时预览。

|接口|用途|
|---|---|
|`font_dialog(name: str)`|创建字体对话框|
|`font: font`|读写字体；包含family、size、bold和italic。名称按系统已安装字体校验并规范大小写和两侧空白|
|`default_font: font`|读写“默认值”按钮恢复的字体|
|`font_family_list: list[str]`|只读；全部系统字体名称|
|`accepted: bool`|只读；是否确定接受|
|`get_font()`、`set_font(value)`|读取字体副本或设置字体|
|`get_default_font()`、`set_default_font(value)`|读取默认字体副本或设置默认字体|
|`show_dialog(owner: window) -> dialog_future`|记录原始字体并显示模态对话框|

无效字体名称、零字号、超出uint64范围或渲染器无法处理的字号会被拒绝。取消、关闭或隐藏时恢复原始字体；确定后可在on_closed中读取accepted和font。预览区缩放大字号，返回值保留原始字号。

```python
dialog = font_dialog("choose_font")
dialog.font = font("Segoe UI", 24, True, False)
dialog.default_font = font()
dialog.show_dialog(owner)
```

### `messagebox`与`show_message`

消息按照当前字体自动换行，优先在单词／路径分隔处折行，长连续字符按字素边界折行。窗口随内容适度增高，超长消息通过滚动条或指向正文的手柄摇杆阅读，字号保持原值。`message`始终返回输入原文，保留原有CRLF和完整路径；显示折行独立于原文。正文为只读显示区，操作按钮位于正文下方。

`messagebox(name)`创建实例，`message`读写提示文字，`icon`读写图标，`button_list`读写`messagebox_button(result,text)`列表。`set_button_set(value)`设置标准按钮组合，`result_enum`只读并返回标准结果枚举，`result_future`只读并返回显示后的dialog_future；继承的`dialog_result`保留原始字符串，支持自定义按钮结果。

|枚举|成员|
|---|---|
|`messagebox_icon`|`none=0`、`error=0x10`、`question=0x20`、`warning=0x30`、`information=0x40`|
|`messagebox_button_set`|`ok=0`、`ok_cancel=1`、`abort_retry_ignore=2`、`yes_no_cancel=3`、`yes_no=4`、`retry_cancel=5`|
|`messagebox_result`|`none=0`、`ok=1`、`cancel=2`、`abort=3`、`retry=4`、`ignore=5`、`yes=6`、`no=7`|

实例`dialog.show()`和`dialog.show_dialog(owner)`沿用普通窗口调用方式。便利函数`show_message`和`show_input`位于模块级，分别返回messagebox和inputbox实例。

三个消息框枚举的数值与VB／Win32一致。Python可通过int(枚举成员)读取标准数值。

`show_message(owner,message,title = "",button_set = messagebox_button_set.ok,icon = messagebox_icon.information) -> messagebox`创建并显示消息框。图标使用Windows系统图像，按钮文字按当前语言显示；空标题使用默认标题。返回后继续运行主循环，使用`on_closed`读取result_enum或dialog_result；也可查询result_future.is_done()。原有实例方法`show()`、`show_dialog(owner)`保持可用。

```python
notification = show_message(owner, "导出成功", "导出", messagebox_button_set.ok, messagebox_icon.information)
```

### `inputbox`与`show_input`

`inputbox(name)`提供`prompt`、`text`、`max_length`、`charset`属性及只读`accepted`。`show_input(owner,prompt,title = "",initial_text = "") -> inputbox`创建、配置并显示输入框。`on_closed`中通过accepted区分确定和取消，通过text取得输入。用户可以确认空文字，也可以输入cancel这个单词。

### 文件对话框

`file_open_dialog(name)`与`file_save_dialog(name)`继承`file_dialog`。界面顶部为紧凑的后退、前进、上一级系统字形按钮、地址栏和Go图标。导航按钮和列表行高为40逻辑像素，图标具有悬停提示；地址栏Enter可跳转。后退／前进恢复访问历史，新目录导航清除前进分支。下方保留快捷位置、带系统图标的文件详细列表，底部文件名与文件类型左对齐两行，打开／保存与取消按钮在右侧竖排。实际文件路径与本地化显示名分别处理，目录和图标后台加载。

|属性／方法|用途|
|---|---|
|`directory: str`|只读，当前目录|
|`set_directory(directory: str) -> bool`|切换目录；失败保留当前目录并报告错误|
|`filename: str`|读写文件名|
|`selected_path: str`|只读，确定后的完整路径；取消为空|
|`status_text: str`|只读，当前实际状态或错误|
|`loading: bool`|只读，后台目录请求是否正在处理|
|`filter_list: list[file_filter]`|文件类型列表，默认所有文件；赋值后选择第0项|
|`filter_index: int`|从0开始的选定类型索引；切换后保留文件名并刷新列表|
|`file_save_dialog.confirm_overwrite: bool`|默认True；已有文件弹出模态messagebox，Yes接受，No或Cancel保留保存对话框|
|`file_save_dialog.default_extension: str`|默认扩展名，允许前导点；空值从选定类型推导|

`file_filter(name: str,pattern_list: list[str])`记录类型显示名和一个或多个文件名模式，也支持无参数构造后赋值name和pattern_list。模式支持`*`和`?`，大小写按Windows规则比较，`*.*`显示全部文件。文件夹始终保留，用户也可显式输入其它扩展名的文件名。

打开时检查文件实际存在；保存时返回路径。保存文件名缺少扩展名时，使用default_extension或选定类型中第一个具体的`*.扩展名`模式。

```python
dialog = file_save_dialog("save_design")
dialog.filter_list = [file_filter("EasyVR UI", ["*.easyvrui"]), file_filter("All files", ["*.*"])]
dialog.filename = "window1"
dialog.show_dialog(owner)
```

## 编辑与页签关闭接口

`tabcontrol.page_close_button_visible`默认False；设为True后显示页签关闭图标。`on_page_close`事件数据包含page_id和从0开始的index。应用在回调中完成保存判断并移除页面。点击关闭图标或聚焦页签时按Delete会触发请求。

编辑器焦点下，Ctrl+Z撤销、Ctrl+Y或Ctrl+Shift+Z恢复文本编辑，优先于应用菜单快捷键。菜单支持嵌套submenu、separator和`&A`／`(&A)`助记键。

应用存在显示中的窗口时，SDK保护本进程控制台的Ctrl+C，使其作为界面快捷键处理。最后一个显示窗口关闭后释放保护；Ctrl+Break保持控制台原有行为。

普通控件绘制时，render_context的焦点状态采用视觉焦点。输入排空等待期间可暂时显示为未聚焦，逻辑焦点在排空完成后切换。

## 集合控件空白点击与默认输入法

`selection_control`可从`easyvr`、`easyvr.control`或`easyvr.control.selection_control`导入，继承`text_control`。`item_control/grid/treeview`继承该层，`listbox/combobox`继承`item_control`，`listview`继承`grid`。Python自定义派生类可实现`clear_selection()`并覆写`is_blank_at(local_left, local_top)`；从具体控件派生时可通过`super()`复用原生实现。

|成员|用途|
|---|---|
|`clear_selection_on_blank_click: bool = False`|空白点击时是否清除项选择，支持属性容器读写|
|`get_clear_selection_on_blank_click()`、`set_clear_selection_on_blank_click(value)`|读取、设置布尔配置；value要求bool|
|`on_clear_selection_on_blank_click_changed`|配置变化事件，event.data含`property/old/new`|
|`is_blank_at(local_left, local_top) -> bool`|查询本地坐标是否为项目区域中的空白，可覆盖|
|`clear_selection() -> None`|清除项选择；自定义selection_control派生类负责实现|

listbox、treeview、grid和listview的项目区域空白点击会退出文本编辑、关闭IME/layout，并保留集合控件的键盘导航焦点。配置为True时清除项选择；False时保留项选择。表头、滚动条、列宽调节区及弹出选项按各自功能处理。切换到另一个文本框时，一次点击完成焦点与输入界面的转移；按钮等控件保留各自的焦点及Tab行为。

`engine_configuration.get_current().select_input_provider(id, completion = None, default_provider = False)`的第三个参数控制持久默认IME。选择IME并传True时，请求成功后保存到`%USERPROFILE%\easyvr\ime.json`；False用于普通切换。`provider_info.default_provider`是默认False的只读bool字段，表示持久默认项；`active`表示当前查询会话使用的组件。每个会话分别记忆语言和IME选择。切换对话框的默认IME复选框随选择显示，点击确定才提交；取消保留原配置。当前已激活的IME也能设为默认项。
