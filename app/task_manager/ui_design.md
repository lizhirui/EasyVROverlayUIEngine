任务管理器界面由task_manager_window_ui.easyvruifrm定义，原生Exporter生成同目录的task_manager_window_ui.h和task_manager_window_ui.cpp，task_manager_window继承生成类。

设计文件保存窗口、页签、列表、提示区和按钮的布局，以及列表初始列宽。业务负责本地化列名、读取应用与窗口快照、排序、选择、刷新和确认对话框。

导出命令：

```cmd
design_export_cli.exe repo/app/task_manager/task_manager_window_ui.easyvruifrm --cpp
```

构建时将task_manager_window_ui.cpp与业务源码一起编译。