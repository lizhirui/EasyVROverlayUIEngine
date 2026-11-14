# 应用清单

`.easyvr`是UTF-8标准JSON文件，由Desktop和File Manager通过SDK读取，在调用进程所在机器启动应用。相对路径以清单所在目录为基准。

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
    "single_instance": false,
    "icon":
    {
        "path": "example.png"
    },
    "launch":
    {
        "runtime": "native",
        "executable": "example.exe",
        "working_directory": ".",
        "argument_list": []
    }
}
```

|字段|规则|
|---|---|
|`id`|应用标识，省略时使用清单文件名去掉扩展名的部分|
|`name`|语言名称对象，必须有非空`en`名称|
|`category`|`application`、`desktop`、`layout`或`ime`，默认`application`|
|`single_instance`|是否为单实例应用，默认`false`；实例协调由应用自身完成|
|`icon`|可选图片对象，`path`与`base64`选择其一|
|`launch`|必填启动对象|

名称先匹配完整系统语言，再逐级移除区域或脚本部分，最后使用`en`。例如`zh-Hant-TW`依次查找`zh-hant-tw`、`zh-hant`、`zh`、`en`。语言标签忽略大小写，并将下划线视为连字符；归一化后重复的标签视为错误。

`icon.base64`保存PNG、ICO等Windows图片解码器支持的图片文件原始字节的Base64编码。Desktop直接从内存解码。示例中的`icon`可替换为：

```json
{
    "base64": "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVQIHWP4z8DwHwAFgAI/ScLttAAAAABJRU5ErkJggg=="
}
```

## 启动方式

`launch.runtime`必须为`native`或`python`。

|字段|规则|
|---|---|
|`runtime`|启动方式|
|`executable`|`native`必填，指定可执行文件；`python`可选，指定解释器|
|`module`|`python`必填，指定供`python -m`加载的模块|
|`working_directory`|进程工作目录，默认清单所在目录|
|`python_path_list`|Python模块搜索目录数组，可选；目录须存在|
|`argument_list`|字符串参数数组，可选，默认`[]`|

参数逐项传递给目标进程，保留空参数、空格、引号、反斜线和Unicode文本。SDK调用`launch_application`传入的额外参数追加在清单参数后面。工作目录须存在；名称、标识、路径与参数中的NUL字符视为错误。

Python使用`launch.executable`指定的解释器，默认`python.exe`；单个文件名从PATH搜索，带目录的相对路径以清单目录为基准。模块目录通过`working_directory`与`python_path_list`配置，SDK设置Python原生模块所在目录并禁用字节码文件生成。

```json
{
    "id": "python_example",
    "name":
    {
        "en": "Python Example",
        "zh": "Python示例"
    },
    "launch":
    {
        "runtime": "python",
        "module": "example",
        "working_directory": ".",
        "python_path_list":
        [
            "../../sdk/api/python"
        ],
        "argument_list": []
    }
}
```

## Desktop关联

Desktop读取`%USERPROFILE%\easyvr\desktop\config.json`，USERPROFILE缺失时使用HOME。`application_list`中的相对路径以该配置文件所在目录为基准，列表只保存清单路径。程序名称、图标和启动方式从对应清单读取。

```json
{
    "application_list":
    [
        "file_manager.easyvr",
        "task_manager.easyvr",
        "form_designer.easyvr"
    ]
}
```

Desktop扫描可执行文件同目录中的有效清单并添加应用，过滤Desktop、layout与IME。列表中的失效清单在界面显示为不可用计数；点击刷新重新读取配置与清单。

File Manager的文件关联目标同样是`.easyvr`路径，启动时将被打开文件的路径作为额外参数传递。
