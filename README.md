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
- 3 号：SQLite 建表脚本、演示数据和借阅接口草案。见 [database-contract.md](docs/database-contract.md)。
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

四号账号模块也可使用 qmake：

```powershell
qmake qt-library-management.pro
mingw32-make
```

账号测试工程位于 `tests/accounts/accounts_tests.pro`。

## 本地演示

完成部署后可直接双击项目根目录的 `run-app.cmd`。当前演示账号：

| 身份 | 用户名 | 密码 |
| --- | --- | --- |
| 管理员 | `admin` | `Admin123` |
| 读者 | `reader` | `Reader123` |
| 已停用读者 | `disabled_reader` | `Reader123` |
| 借阅中读者 | `loan_reader` | `Reader123` |
