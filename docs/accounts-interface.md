# 账号与会话接口说明

## 已实现范围

- 登录校验：用户名、PBKDF2-SHA256 带盐密码、停用账号拦截。
- 统一会话 `UserSession`：`userId`、`username`、`displayName`、`role`。
- 角色分流：管理员进入管理端导航，读者进入读者端导航。
- 管理员读者管理：查询、新增、编辑、停用、启用。
- 有未归还图书的读者不允许停用，具体借阅判断通过回调注入。
- SQLite 账号仓储适配，使用 `users` 约定字段和参数绑定。

## 给业务模块的约定

业务接口接收 `UserSession`，至少检查 `session.isValid()`、`session.role` 和记录归属。界面不应自行拼接角色权限判断。

账号相关的写入通过 `IAccountRepository` 完成。三号实现 SQLite 仓储时需保证：

- `users.username` 唯一。
- `users.password_hash` 保存 `PasswordHasher::hashPassword()` 的完整字符串，不保存明文。
- `listReaders()` 只返回 `role = 'reader'` 的账号。
- `updateReader()` 在 `replacePassword = false` 时保留原密码哈希。
- 停用只修改 `is_active`，不删除账号和历史借阅记录。

三项仓库现已提供 `SqliteAccountRepository`。三号初始化 `QSqlDatabase` 后可直接注入：

```cpp
SqliteAccountRepository accountRepository(database);
AuthService authService(accountRepository, passwordHasher);
ReaderAccountService readerService(accountRepository, passwordHasher, activeLoanChecker);
```

该仓储不创建数据库、不执行建表语句，也不管理全局连接生命周期，避免与三号的数据库初始化重复。

`ReaderAccountService` 的 `ActiveLoanChecker` 由借还业务模块注入，例如查询：

```sql
SELECT 1 FROM loans
WHERE reader_id = ? AND returned_at IS NULL
LIMIT 1;
```

## 当前演示数据

首版界面暂用内存仓储以便独立联调：

| 用户名 | 密码 | 角色 | 状态 |
| --- | --- | --- | --- |
| `admin` | `Admin123` | 管理员 | 正常 |
| `reader` | `Reader123` | 读者 | 正常 |
| `disabled_reader` | `Reader123` | 读者 | 已停用 |
| `loan_reader` | `Reader123` | 读者 | 模拟有未还图书 |

这些是虚构联调数据。数据库接入后，入口仓储可替换为 `SqliteAccountRepository`。
