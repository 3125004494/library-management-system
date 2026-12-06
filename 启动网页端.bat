@echo off
chcp 65001 >nul
cd /d "%~dp0"

if not exist "web_bridge.exe" (
    echo [1/2] 正在编译 C 桥接程序 web_bridge.exe ...
    gcc -Wall -Wextra -std=c99 -O2 -o web_bridge.exe web_bridge.c book.c btree.c
    if errorlevel 1 (
        echo 编译失败，请检查是否已安装 gcc 并配置到 PATH。
        pause
        exit /b 1
    )
)

echo [2/2] 正在启动文献管理系统本地 Web 服务（http://127.0.0.1:8080/）...
echo 如浏览器未自动打开，请手动访问：http://127.0.0.1:8080/
start "" http://127.0.0.1:8080/
python web_server.py --port 8080
pause
