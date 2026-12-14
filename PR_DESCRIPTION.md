# feat(accounts): 登录增强与读者注册

## 状态

本文档是范围扩展说明和界面确认稿。注册、自动登录、免密登录和验证码尚未接入运行代码，不能视为已完成功能。

## 新增范围

初始分工只包含账号密码登录、角色分流和管理员维护读者。以下功能不在初始任务中：

- 读者自助注册。
- 登录验证码。
- 勾选“下次免密登录”后的持久化自动登录。

## 界面预览

- 登录扩展：[login-enhanced-preview.png](docs/mockups/login-enhanced-preview.png)
- 读者注册：[register-preview.png](docs/mockups/register-preview.png)

## 对账号接口的影响

新增建议接口：

```text
registerReader(username, password, captcha) -> Result
issueRememberToken(userId, deviceName) -> RememberToken
loginWithRememberToken(token) -> UserSession
revokeRememberToken(token) -> Result
createCaptcha() -> CaptchaChallenge
verifyCaptcha(challengeId, answer) -> Result
```

需要新增固定错误类型：

- `RegistrationClosed`
- `UsernameTaken`
- `WeakPassword`
- `CaptchaRequired`
- `CaptchaInvalid`
- `RememberTokenExpired`
- `RememberTokenRevoked`

## 对数据库的影响

自动登录和免密登录不能保存明文密码，也不能只把用户名写进本地配置。建议三号新增持久化会话表：

```sql
auth_tokens(
    id,
    user_id,
    token_hash,
    created_at,
    expires_at,
    revoked_at,
    device_name
)
```

业务接口仍使用 `UserSession.userId` 和 `UserSession.role`，图书、借阅接口无需改变参数结构。

免密登录流程：

1. 首次使用用户名和密码登录，并勾选“下次免密登录”。
2. 登录成功后生成随机令牌；令牌哈希写入 `auth_tokens`，原始令牌保存在本机配置或 Windows 凭据存储中。
3. 下次启动时读取本机令牌，查询 `auth_tokens`，校验有效期、撤销状态和账号启用状态。
4. 校验成功后直接创建 `UserSession` 进入对应主界面。
5. 令牌无效、过期、被撤销或账号已停用时，回到普通登录页。

## 需要确认的规则

1. 读者注册后是立即启用，还是进入待管理员审核状态。
2. 注册不收集真实姓名；`display_name` 默认使用用户名，或后续允许读者自行设置昵称。
3. 验证码是始终显示，还是连续登录失败后显示。
4. 令牌默认有效期和同一账号允许保留的设备数量。

## 对其他成员的影响

- 三号：新增注册写入、令牌表、令牌过期与撤销清理。
- 一号：读者管理页需要展示“待审核”状态时，`users` 状态字段不能继续只有布尔值。
- 二号：登录成功后会话格式不变，借阅接口不用改动。
- 全组：确认新增范围后再合并运行代码。

## 验收草案

- 新读者可注册，重复用户名和弱密码被拒绝。
- 验证码错误时不能注册或登录。
- 自动登录只保存令牌，不保存明文密码。
- 令牌过期或撤销后必须重新输入密码。
- 停用账号即使持有有效令牌也不能登录。
- 注册用户的角色只能是 `reader`，不能自助创建管理员。
