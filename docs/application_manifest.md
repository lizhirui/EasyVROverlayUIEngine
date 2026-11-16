# 应用清单

`.easyvrui`是UTF-8标准JSON文件。Desktop和File Manager通过SDK读取清单，在调用进程所在机器启动应用。路径以清单所在目录为基准，启动后的工作目录也是清单所在目录。

## 清单结构

```json
{
    "id": "example",
    "name":
    {
        "en": "Example",
        "zh": "示例",
        "ja": "サンプル"
    },
    "category": "application",
    "icon":
    {
        "path": "example.ico"
    },
    "launch":
    {
        "runtime": "native",
        "executable": "example.exe",
        "argument_list": []
    }
}
```

|字段|规则|
|---|---|
|`id`|应用标识，省略时使用清单文件名去掉扩展名的部分|
|`name`|语言名称对象，必须包含非空的`en`名称|
|`category`|`application`、`desktop`、`layout`或`ime`，默认`application`|
|`icon`|可选图片对象，包含`path`或`base64`中的一项|
|`launch`|必填启动对象|

顶层只接受表中字段。应用按自身需求协调实例数量。

名称先匹配完整系统语言，再逐级移除区域或脚本部分，最后使用`en`。例如`zh-Hant-TW`依次查找`zh-hant-tw`、`zh-hant`、`zh`、`en`。语言标签忽略大小写，并将下划线视为连字符；归一化后重复的标签视为错误。

`icon.path`指定图片文件。`icon.base64`保存PNG、ICO等Windows图片解码器支持的图片文件原始字节的Base64编码，Desktop从内存解码。下面是可替换上例`icon`值的图片对象：

```json
{
    "base64": "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVQIHWP4z8DwHwAFgAI/ScLttAAAAABJRU5ErkJggg=="
}
```

## 原生程序

`launch.runtime`为`native`，启动对象接受以下字段：

|字段|规则|
|---|---|
|`runtime`|必填，值为`native`|
|`executable`|必填，可执行文件路径|
|`argument_list`|可选字符串参数数组，默认`[]`|

可执行文件的相对路径以清单所在目录为基准。

## Python程序

`launch.runtime`为`python`，启动对象接受以下字段：

|字段|规则|
|---|---|
|`runtime`|必填，值为`python`|
|`script`|必填，Python主文件路径|
|`argument_list`|可选字符串参数数组，默认`[]`|

```json
{
    "id": "python_example",
    "name":
    {
        "en": "Python Example",
        "zh": "Python示例",
        "ja": "Pythonサンプル"
    },
    "launch":
    {
        "runtime": "python",
        "script": "main.py",
        "argument_list": []
    }
}
```

SDK通过PATH中的`python.exe`执行`python.exe -B <主文件> <参数列表>`，主文件必须存在。应用入口负责导入Python API；仓库中的示例入口为`repo/app/demo/python/main.py`。SDK为子进程设置`EASYVRUI_NATIVE_DIR`，指向当前原生框架所在目录，并通过`PYTHONDONTWRITEBYTECODE=1`禁用字节码文件生成。

## 参数与连接信息

`argument_list`中的参数逐项传递，保留空参数、空格、引号、反斜线和Unicode文本。`launch_application(manifest_path, extra_argument_list)`将额外参数追加在清单参数之后。名称、标识、路径与参数中的NUL字符视为错误。

如果清单参数和额外参数均未提供远程连接选项，SDK将调用进程现有的`--easyvrui-host=`、`--easyvrui-port=`、`--easyvrui-access-credential=`及`--easyvrui-public-key-fingerprint=`选项传给新进程。主动提供远程连接信息时，应按[远程SDK连接规则](engine.md)提供完整配置。

## Desktop应用列表

Desktop读取`%USERPROFILE%\easyvrui\desktop\config.json`，USERPROFILE缺失时使用HOME。`application_list`只保存清单路径，其中相对路径以配置文件所在目录为基准。名称、图标和启动方式从对应清单读取。

```json
{
    "application_list":
    [
        "D:/EasyVRUI/task_manager.easyvrui",
        "D:/EasyVRUI/file_manager.easyvrui",
        "D:/EasyVRUI/form_designer.easyvrui"
    ]
}
```

Desktop扫描其可执行文件同目录中的有效清单并补充应用，按`category`过滤Desktop、layout和IME。列表中的失效清单在界面显示为不可用计数；点击刷新重新读取配置与清单。

## File Manager文件关联

File Manager从其可执行文件同目录中的`file_manager.json`读取`association_map`。键为带点的文件扩展名，按大小写不敏感处理；值为`.easyvrui`清单路径，相对路径以File Manager可执行文件所在目录为基准。

下面是配置中的关联部分，其他浏览设置可以与其并列：

```json
{
    "association_map":
    {
        ".easyvruifrm": "form_designer.easyvrui"
    }
}
```

双击`.easyvrui`文件直接启动清单中的程序；双击已关联文件，则启动对应清单并将该文件的绝对路径作为额外参数传递。如果同目录存在`form_designer.easyvrui`且尚未配置`.easyvruifrm`关联，File Manager会添加该默认关联。
