# Qt 图书馆管理系统

软件工程初级实训课程项目。四人协作完成一个 Windows 桌面程序，覆盖图书管理、读者查询、借书和还书。

## 四人分工

| 成员 | 负责模块 |
| --- | --- |
| 1 号 | 管理员图书管理、全馆借阅记录页面 |
| 2 号 | 读者端查书、借还操作、个人借阅记录页面 |
| 3 号 | SQLite 表结构、借还业务、库存一致性 |
| 4 号 | 登录、角色分流、管理员读者管理 |

完整边界见 [项目规划](docs/project-plan.md)。

## 当前进度

- 1 号：图书列表、搜索、新增、编辑、下架和全馆借阅记录页，22 个自动化用例通过。接口见 [interface-catalog.md](docs/interface-catalog.md)。
- 2 号：读者查书、借阅、归还和我的借阅页面。
- 3 号：SQLite 建表脚本、演示数据、借还事务和借阅记录查询。见 [数据库与借阅接口](docs/database-contract.md)。
- 4 号：登录、PBKDF2-SHA256 密码哈希、角色分流、管理员读者管理、SQLite 账号仓储适配和账号测试。

四号模块接口见 [accounts-interface.md](docs/accounts-interface.md)，界面截图见 [docs/screenshots](docs/screenshots)。

注册、验证码和勾选后的免密自动登录属于后续范围扩展，目前只有界面预览和接口方案，见 [PR_DESCRIPTION.md](PR_DESCRIPTION.md)。

## 构建

使用 Qt Creator 打开 `CMakeLists.txt`，选择 Qt 6 Kit 后构建。命令行示例：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=D:/QT/6.12.0/mingw_64
cmake --build build
ctest --test-dir build --output-on-failure
```

同一应用也可以使用 qmake 构建。

```powershell
qmake qt-library-management.pro
mingw32-make
```

账号测试工程位于 `tests/accounts/accounts_tests.pro`。

## 启动与联调

正常启动时应用使用本机应用数据目录下的 `library.sqlite3`。空白库在首次启动时提示创建管理员。用 qmake 构建并部署后可双击 `run-app.cmd` 启动。

构建后可用 `--demo` 启动带虚构账号和书目的独立演示库。演示库默认保存在同一应用数据目录下的 `library-demo.sqlite3`。如需指定文件，可传入 `--database <路径>`。

```powershell
.\build\qt_library_management.exe --demo
```

| 身份 | 用户名 | 演示密码 |
| --- | --- | --- |
| 管理员 | `demo-admin` | `Admin123` |
| 读者甲 | `demo-reader-a` | `Reader123` |
| 读者乙 | `demo-reader-b` | `Reader123` |

用读者乙登录，搜索 `DEMO-001` 并借出剩余一册。在「我的借阅」归还后，可借数量恢复为 1。退出并切到管理员账号后，可以在「借阅记录」看到对应的已归还记录。此时重启程序，SQLite 会保留借阅历史和库存。
