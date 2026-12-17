# 1 号模块接口说明（图书管理）

适用范围：`src/catalog/`。本文档是 1 号与其他三人联调时的契约草案，字段与接口名以
[project-plan.md](project-plan.md) 第 2、3 节为准，落地细节在此固定。

## 1. 模块边界

| 做 | 不做 |
| --- | --- |
| `books` 表的资料维护：编号、书名、作者、馆藏总量、在架状态 | 借出 / 归还造成的库存扣减与恢复（3 号） |
| 书目查询 `searchBooks`，供管理页和 2 号读者端共用 | 借阅记录写入、`loans` 表结构（3 号） |
| 馆藏总量调整规则：保留已借数量，低于已借数量时失败 | 账号、登录、角色分流（4 号） |
| 全馆借阅记录页面（只读，消费 3 号的接口） | 读者个人页布局（2 号） |

## 2. 文件

```
src/common/session.h          会话类型草案（4 号提供正式版本后替换）
src/common/business_error.h   业务错误码草案（与 3 号合并为公共头）
src/catalog/catalog_types.h   BookRecord / BookDraft / BookResult / BookListResult
src/catalog/book_service.*    CatalogService：唯一业务入口
src/catalog/book_dialog.*     新增 / 编辑图书对话框
src/catalog/admin_catalog_page.* 管理员图书列表页
src/catalog/loan_query.h      ILoanQuery：全馆借阅记录只读契约
src/catalog/admin_loan_page.* 全馆借阅记录页
tests/                        自动化测试与本地演示程序
tools/build-local.ps1         本机直连编译脚本（备用，见测试报告）
```

## 3. 数据契约

1 号读写 `books` 表以下列，字段名不可随意改动：

| 字段 | 类型 | 约束 |
| --- | --- | --- |
| `id` | INTEGER | 主键，内部编号，界面不展示 |
| `code` | TEXT | 非空、唯一（不区分大小写），≤ 32 字符，业务编号 |
| `title` | TEXT | 非空，≤ 200 字符 |
| `author` | TEXT | 非空，≤ 100 字符 |
| `total_count` | INTEGER | ≥ 0，馆藏总量 |
| `available_count` | INTEGER | `0 ≤ available_count ≤ total_count` |
| `is_active` | INTEGER | 0 / 1，下架后读者查询不到 |

**不变量**：`借出数量 = total_count - available_count`，且 `available_count ≥ 0`。
1 号只按差值移动 `available_count`，不重算借出数量，因此不会覆盖 3 号写入的借出数据。

```text
调整馆藏：delta = new_total - old_total
          available_count += delta
          要求 available_count + delta ≥ 0，即 new_total ≥ 已借数量
```

`loans` 表 1 号只读两个事实：记录存在、`returned_at` 是否为空（判断能否下架）。

## 4. 接口

```cpp
class CatalogService {
public:
    explicit CatalogService(QSqlDatabase database);   // 连接由调用方持有，启用外键

    BookListResult searchBooks(const UserSession &session,
                               const QString &keyword,
                               bool includeInactive = false) const;
    BookResult getBook(const UserSession &session, int bookId) const;

    BookResult addBook(const UserSession &session, const BookDraft &draft);
    BookResult updateBook(const UserSession &session, int bookId, const BookDraft &draft);
    BookResult setTotalCount(const UserSession &session, int bookId, int newTotalCount);
    OperationResult setBookActive(const UserSession &session, int bookId, bool active);
};
```

- `searchBooks`：`keyword` 去首尾空格后匹配书名、作者或编号；空关键字返回全部。
  读者结果强制只含 `is_active = 1`；`includeInactive` 只对管理员生效。
  `%`、`_`、`\` 按字面量处理（`LIKE ... ESCAPE '\'`）。
- `addBook`：`available_count = total_count`，新增时总量必须 ≥ 1。
- `updateBook`：只改编号 / 书名 / 作者，库存字段不动。
- `setTotalCount`：见上面的不变量；用条件 `UPDATE` 兜住并发写入。
- `setBookActive(false)`：存在 `returned_at IS NULL` 的记录时返回 `HasActiveLoans`，
  下架只改 `is_active`，不删除书目与历史记录。

## 5. 错误码

界面按枚举分支，`message` 仅用于显示。

| 错误 | 触发场景 |
| --- | --- |
| `None` | 成功 |
| `NotAuthenticated` | 会话无效（无 `userId` 或无角色） |
| `PermissionDenied` | 读者调用管理操作 |
| `InvalidArgument` | 字段为空、超长、数量越界 |
| `DuplicateCode` | 编号重复（忽略大小写） |
| `NotFound` | 图书不存在，或读者访问已下架图书 |
| `StockBelowBorrowed` | 新馆藏总量低于已借出数量 |
| `HasActiveLoans` | 有未归还记录时下架 |
| `DatabaseError` | 事务失败、写入失败，已回滚 |

`StockBelowBorrowed`、`HasActiveLoans` 是 1 号新增的错误类型，需要并入
`business_error.h` 的公共枚举（3 号确认）。

## 6. 与其他成员的对接

| 对接方 | 1 号提供 / 需要 | 联调动作 |
| --- | --- | --- |
| 2 号 | 直接构造 `CatalogService` 调 `searchBooks(readerSession, 关键字)`；结果里的 `availableCount` 就是可借数量 | 读者端不要自己写 SQL，也不要过滤 `is_active`（服务已过滤） |
| 3 号 | `ILoanQuery::listLoans(session)` 的实现；`books` 表的读写字段 | 借书时 `available_count - 1`、还书 `+ 1` 请在事务里做；下架判定依赖 `loans.returned_at` |
| 4 号 | `UserSession { userId, username, role, displayName }` 与 `login()` | 已采用 4 号正式会话类型，`src/common/session.h` 由账号模块维护，调用点不变 |

### 图书管理页行为补充（Issue #7）

- 页面顶部 `statsLabel` 统计当前列表：`范围：N 种书目，M 册馆藏 · 统计受/未受筛选影响`。
  范围取值为 `全馆（含已下架）`、`在架书目（不含已下架）` 或 `当前筛选结果（关键字）`；
  关键字为空且勾选"显示已下架"时显示"未受筛选影响"（千册库即 68 种、1,000 册）。
- 书名、作者、编号单元格均设置完整内容 tooltip；借阅记录页的编号、书名、读者、时间同样
  带 tooltip。图书行仍可双击进入编辑对话框查看全部字段。

全馆借阅记录页只依赖 `ILoanQuery`，不直接读 `loans` 表：

```cpp
LoanListResult result = loanQuery->listLoans(adminSession); // 管理员拿到全馆记录
```

演示程序里的 `DemoTemporaryLoanQuery`（`tests/demo_app/main.cpp`）只是 3 号接口落地前的
临时替身，联调时删除并注入 3 号的实现。

## 7. 待确认

1. `books` / `loans` 的建表脚本以 3 号 `db/schema.sql` 为准；1 号测试与演示脚本现已直接
   加载该文件（含触发器），不再维护独立 fixture。
2. `UserSession` 已采用 4 号正式定义；错误码公共头（3 号）确认后删除"草案"标记。
3. 下架时 "有未归还记录" 的判定，如 3 号在借还事务中已做前置校验，1 号这一层仍保留，
   作为界面误操作的最后一道防线。
