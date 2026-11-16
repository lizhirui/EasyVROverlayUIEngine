桌面界面由desktop_window_ui.easyvruifrm定义，原生Exporter生成同目录的desktop_window_ui.h和desktop_window_ui.cpp，desktop_window继承生成类。

设计文件保存时钟区、网络区、标题、刷新按钮、标准scrollpanel和错误提示区的静态属性。应用卡片由desktop_configuration的数据生成，desktop_app_tile保留自身绘图与点击行为；时钟、网络状态和界面文字由业务更新。

导出命令：

```cmd
design_export_cli.exe repo/app/desktop/desktop_window_ui.easyvruifrm --cpp
```

构建时将desktop_window_ui.cpp与业务源码一起编译。