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

账号相关的写入通过 `IAccountRepository` 完成。SQLite 仓储遵循以下约定。

- `users.username` 唯一。
- `users.password_hash` 保存 `PasswordHasher::hashPassword()` 的完整字符串，不保存明文。
- `listReaders()` 只返回 `role = 'reader'` 的账号。
- `updateReader()` 在 `replacePassword = false` 时保留原密码哈希。
- 停用只修改 `is_active`，不删除账号和历史借阅记录。

主程序初始化共享的 `QSqlDatabase` 后，将 `SqliteAccountRepository` 注入账号服务。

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

## 演示数据

以 `--demo` 启动时，应用在独立 SQLite 演示库中创建虚构账号和借阅数据。可以尝试用 `demo-reader-disabled` 和演示读者密码登录，检查停用拦截。其他账号与操作步骤见 [启动与联调](../README.md#启动与联调)。
