文件管理器界面由file_manager_window_ui.easyvruifrm定义，原生Exporter生成同目录的file_manager_window_ui.h和file_manager_window_ui.cpp，file_manager_window继承生成类。

静态控件通过生成字段绑定到业务成员。设计中的blank_iconview_entry保存图标区矩形，设计器将其标为黑色。业务读取矩形和集合索引，销毁占位并在原索引插入icon_view，保持控件层级。

icon_view保留绘图、输入和视图模式实现。目录、磁盘、Shell图标及文件监视结果由业务线程提供；布局与默认样式来自设计文件和控件实现。

导出命令：

```cmd
design_export_cli.exe repo/app/file_manager/file_manager_window_ui.easyvruifrm --cpp
```

构建时将file_manager_window_ui.cpp与业务源码一起编译。