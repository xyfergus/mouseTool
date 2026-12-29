# 鼠标连点

一个用 C 和 Win32 API 写的 Windows 托盘工具。按下快捷键并松开 Alt 后，程序会在鼠标当前位置每 0.5 秒点击一次。

## 下载

**[直接下载最新版 mouse-clicker.exe（Windows 64 位）](https://github.com/xyfergus/mouseTool/releases/latest/download/mouse-clicker.exe)** · [查看所有版本](https://github.com/xyfergus/mouseTool/releases)

无需安装，双击即可运行。更新前请先右键单击托盘中的旧版图标，选择“退出”。

## 使用方法

| 快捷键（主键盘数字行） | 功能 | 快捷键被占用时自动改用 |
| --- | --- | --- |
| Alt + 2 | 开启或停止左键连点 | Ctrl + Alt + 2 |
| Alt + 3 | 开启或停止右键连点 | Ctrl + Alt + 3 |

连点时按另一个快捷键可以直接切换左右键。轻晃鼠标来回移动也能停止。启动时的说明窗口会显示本次实际可用的快捷键。

关闭说明窗口后程序继续在托盘运行。单击托盘图标或再次启动程序可以查看说明。右键单击托盘图标，选择“退出”即可关闭程序。

## 从源码构建

在 Windows 上安装 MinGW-w64，并将包含 gcc 和 windres 的 bin 目录加入 PATH。在项目根目录运行以下命令。

```powershell
.\build.bat
.\build\mouse-clicker.exe
```

程序只允许同时运行一个实例。

## 许可证

[MIT](LICENSE)
