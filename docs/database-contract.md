# SQLite 数据库与借阅接口

图书管理、读者端和登录模块共用同一个 SQLite 数据库连接。[建表脚本](../db/schema.sql)和[演示数据脚本](../db/demo-data.sql)可在空白 SQLite 库运行。

## 表字段

| 表 | 字段与约定 |
| --- | --- |
| `books` | `id` 为整数主键。`code` 为唯一图书编号，界面可显示和搜索。`title`、`author` 为文本。`total_count`、`available_count` 为整数，满足 `0 ≤ available_count ≤ total_count`。`is_active` 为 `1` 时在架，`0` 时下架。 |
| `users` | `id` 为整数主键。`username` 为唯一登录名。`display_name` 用于展示。`password_hash` 保存账号模块生成的 PBKDF2-SHA256 带盐哈希。`role` 为 `admin` 或 `reader`。`is_active` 为 `1` 时启用，`0` 时停用。 |
| `loans` | `id` 为整数主键。`book_id` 对应 `books.id`，`reader_id` 对应 `users.id`。`borrowed_at` 为借出时间，`returned_at` 为归还时间。时间统一存 UTC 文本 `YYYY-MM-DDTHH:MM:SSZ`，界面可转换为本地时间。`returned_at` 为 `NULL` 表示未归还。 |

- 每笔借阅对应一本书的一册。按书目统计时，可借量等于馆藏总量减去未归还笔数。建表约束检查库存范围，借还业务事务负责保持库存与记录一致。
- 同一读者对同一书目最多有一笔未归还记录。归还后可以再次借阅，并新增一笔记录。
- 下架和停用更新状态字段，历史借阅继续关联原主键。图书有未归还记录时暂缓下架，读者有未归还记录时暂缓停用。这两项检查分别由图书管理和账号管理负责。
- 图书管理用 `available_count = 新馆藏总量 - 已借数量` 调整库存。已借数量为调整前的 `total_count - available_count`。先检查新总量足以覆盖已借数量，再在同一写事务内更新两个库存字段。

## 借阅模块接口

入口为 [CirculationService](../src/circulation/circulation_service.h)。登录模块提供带 `userId` 和 `role` 的 `UserSession`。

| 接口 | 调用方 | 输入、结果和权限 |
| --- | --- | --- |
| `borrowBook(session, bookId)` | 2 号 | 启用的读者传 `books.id`。图书在架且有库存时，扣 1 册并写入借阅记录，两项在同一事务提交。成功后刷新借阅列表可获取记录编号。 |
| `returnBook(session, loanId)` | 2 号 | 启用的读者传 `loans.id`，只可归还自己尚未归还的记录。恢复 1 册库存和写入归还时间在同一事务提交。成功后可刷新界面。 |
| `listLoans(session)` | 1、2 号 | 启用的管理员查看全馆记录，启用的读者查看自己的记录。建议返回记录 ID、图书内部 ID、图书编号、书名、读者 ID、读者显示名、借出时间和可空的归还时间。按借出时间降序排列，同一时间按记录 ID 降序排列。 |

业务层根据 `session.userId` 读取当前账号，核对状态和角色。失败结果包含[固定错误码](../src/common/business_error.h)和可显示的提示。查询无记录时返回成功的空列表。

## 初始化与演示

连接 SQLite 后，在开启事务前执行 `PRAGMA foreign_keys = ON`，读取 `PRAGMA foreign_keys` 确认返回 `1`。正常启动初始化表结构，空白库提示创建管理员。`--demo` 在独立的空白库中一次性写入演示数据和演示账号哈希。应用按语句执行脚本，任一句失败就停止并回滚该事务。涉及用户输入的查询用参数绑定。

可用 `sqlite3` 命令行从项目根目录新建一个临时库，查看未经应用初始化的演示数据。`PRAGMA foreign_key_check` 应返回零行。

```text
sqlite3 library-demo.sqlite3
.bail on
.read db/schema.sql
.read db/demo-data.sql
SELECT code, total_count, available_count, is_active FROM books ORDER BY id;
PRAGMA foreign_key_check;
.quit
```

也可以在项目根目录启动 Python 3，用内存库查看演示数据。

```python
import sqlite3
from pathlib import Path

db = sqlite3.connect(":memory:")
for filename in ("db/schema.sql", "db/demo-data.sql"):
    db.executescript(Path(filename).read_text(encoding="utf-8"))
print(db.execute("SELECT code, total_count, available_count, is_active FROM books ORDER BY id").fetchall())
assert db.execute("PRAGMA foreign_key_check").fetchall() == []
db.close()
```

| 图书 | 馆藏／可借 | 演示场景 |
| --- | --- | --- |
| `DEMO-001` 星港图书馆 | 2／1 | 演示读者甲已借 1 册，可用于检查重复借阅，演示读者乙仍有库存可借。 |
| `DEMO-002` 松风拾页 | 1／0 | 演示读者乙已借出唯一一册，可检查无库存、归还后的库存恢复。 |
| `DEMO-003` 旧城书房 | 1／1 | 图书已下架，原读者已停用，管理员仍能查到已归还的历史记录。 |

SQL 演示数据还包含一位管理员，脚本中的哈希字段为占位值。应用以 `--demo` 初始化独立演示库时，为演示账号写入登录模块生成的带盐哈希。演示账号及启动方式见 [README](../README.md#启动与联调)。数据库文件、正式登录口令和真实个人信息留在公共仓库之外。
