# 1 号模块测试记录

日期：2026-12-09　|　分支：本地开发（未提交）　|　模块：`src/catalog/`

## 1. 环境

| 项目 | 版本 / 路径 |
| --- | --- |
| 系统 | Windows 10/11 x64 |
| Qt | 6.12.0 `mingw_64`，`C:\Qt\6.12.0\mingw_64` |
| 编译器 | MinGW GCC 13.1.0（`C:\Qt\Tools\mingw1310_64`） |
| 构建 | CMake 3.30.5 + Ninja；另有 `tools/build-local.ps1` 直连 g++ 方案 |
| 数据库 | SQLite（Qt `QSQLITE` 驱动，随 Qt 安装） |
| 测试框架 | Qt Test 6.12.0 |

## 2. 构建与运行

推荐方式（普通 PowerShell）：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/mingw_64
cmake --build build
ctest --test-dir build --output-on-failure
```

在 DSH 沙箱终端里，CMake 的 `try_compile` 子进程会卡在 ABI 检测，因此本次验收使用直连脚本：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build-local.ps1 -Run
.\build-local\catalog_demo.exe            # 本地演示窗口
.\build-local\catalog_demo.exe --screenshot out.png --tab 1
```

脚本产物在 `build-local/`，数据库文件在 `.test-work/`，均不入库。

## 3. 结果汇总

```
18 passed, 0 failed   (tst_catalog      书目服务与库存规则)
12 passed, 0 failed   (tst_catalog_ui   界面装配、统计与长文本查看)
```

合计 26 个业务用例 + 4 个生命周期钩子，全部通过。测试与演示脚本已直接加载 3 号维护的
正式建表脚本 `db/schema.sql`（含触发器），不再使用独立的 fixture 副本。

## 4. 服务层用例（`tests/tst_catalog.cpp`）

| 用例 | 验证点 | 结果 |
| --- | --- | --- |
| `addBookMakesItSearchable` | 新增后总量 = 可借量，读者可查到 | 通过 |
| `addBookRejectsDuplicateCodeIgnoringCase` | `B-2001` 与 `b-2001` 视为重复，提示可见 | 通过 |
| `addBookRequiresAdmin` | 读者 / 无效会话被拒绝（`PermissionDenied` / `NotAuthenticated`） | 通过 |
| `addBookValidatesFields` | 空书名、空编号、总量 0 被拒绝且不落库 | 通过 |
| `searchMatchesTitleAuthorAndCode` | 书名 / 作者 / 编号三路匹配，空关键字返回全部 | 通过 |
| `searchEscapesLikeWildcards` | `%`、`_` 按字面量匹配，不会误命中 | 通过 |
| `readerCannotSeeInactiveBooks` | 下架后读者查询、按 id 取书均不可见 | 通过 |
| `adminCanListInactiveBooks` | 管理员勾选"显示已下架"可看到，状态正确 | 通过 |
| `editingProfileKeepsStock` | 改书名 / 作者不影响库存 | 通过 |
| `raisingTotalKeepsBorrowedCount` | 总量 2→5 时已借 1 不变，可借 1→4；再降到 1 后可借 0 | 通过 |
| `totalBelowBorrowedIsRejected` | 已借 1 册时把总量改成 0 被拒绝，数据未变 | 通过 |
| `deactivateBlockedWhileLoanOpen` | 有未归还记录时下架返回 `HasActiveLoans` | 通过 |
| `deactivateAfterReturnKeepsHistory` | 归还后可下架，`loans` 行仍在，管理员仍可查到该书 | 通过 |
| `reactivateMakesBookVisibleAgain` | 恢复上架后读者重新可查 | 通过 |
| `failedInsertRollsBack` | 用触发器注入写入失败，返回 `DatabaseError` 且无脏数据 | 通过 |
| `invalidSessionIsRejected` | 有 id 无角色视为未登录 | 通过 |

## 5. 界面用例（`tests/tst_catalog_ui.cpp`）

| 用例 | 验证点 | 结果 |
| --- | --- | --- |
| `pageListsBooksWithStock` | 7 列齐全，馆藏 / 可借 / 借出 / 状态与库一致，默认隐藏已下架 | 通过 |
| `searchFiltersRows` | 搜索命中 1 行；无结果显示 0 行；清空恢复 | 通过 |
| `inactiveBooksHiddenUntilToggled` | 勾选后多出下架书目且状态为"已下架" | 通过 |
| `selectionDrivesButtons` | 未选中时三个按钮禁用；选中在架 / 下架行时按钮状态正确 | 通过 |
| `loanPageRendersRecords` | 借阅记录 5 列渲染，未归还显示"—"，汇总数字正确 | 通过 |
| `statsLabelReflectsFilters` | 统计标签显示种数 / 册数并标明是否受筛选影响：勾选已下架后变为 3 种 6 册，关键字筛选后变为 1 种 3 册 | 通过 |
| `thousandCopyDatasetShows68Kinds1000Copies` | 68 种、1,000 册（含 3 种下架）数据集下显示"68 种书目 / 1,000 册馆藏 / 未受筛选影响" | 通过 |
| `longTextExposesFullContentInTooltip` | 长书名、长作者、编号的 tooltip 为完整内容，且仍可进入编辑对话框 | 通过 |
| `loanPageExposesFullContentInTooltip` | 借阅记录中的长编号、长书名、读者名在 tooltip 中可查看完整内容 | 通过 |
| `loanPageShowsFailureMessage` | 接口失败时清空表格并显示业务提示 | 通过 |

## 6. 界面截图

图书管理页（可借为 0 的行标红，下架书目默认隐藏）：

![图书管理页](images/catalog.png)

全馆借阅记录页（数据来自 `ILoanQuery` 契约）：

![全馆借阅记录页](images/loans.png)

## 7. 对应验收标准

| 规划中的验收点 | 覆盖用例 |
| --- | --- |
| 新增后可查询 | `addBookMakesItSearchable`、`pageListsBooksWithStock` |
| 重复编号有提示 | `addBookRejectsDuplicateCodeIgnoringCase` |
| 库存调整符合规则 | `raisingTotalKeepsBorrowedCount`、`totalBelowBorrowedIsRejected` |
| 下架后读者查不到该书 | `readerCannotSeeInactiveBooks`、`inactiveBooksHiddenUntilToggled` |
| 历史借阅仍可查 | `deactivateAfterReturnKeepsHistory` |

## 8. 已知限制

1. 已改用 3 号的正式 `db/schema.sql`：测试与演示脚本内置语句切分器，能完整执行其中的触发器。
   千册演示数据（#6/#10）尚未合入，当前演示库仍为 6 种书目；68 种 / 1,000 册统计已用合成数据用例验证。
2. 会话类型已采用 4 号的 `src/common/session.h`（含 `username` 字段）；错误码枚举仍为共享草案。
3. 正式程序的借阅页通过 3 号的 `CirculationService` 提供数据；仅 1 号独立演示程序仍使用
   `DemoTemporaryLoanQuery` 替身。
4. 暂无分页、排序切换、批量导入导出；书目列表按书名排序，中文按码位排序，
   未做拼音排序。长文本通过悬停 tooltip 查看完整内容，未做独立详情窗口。
5. 未做并发压力测试；库存并发只依赖条件 `UPDATE` 与事务保护。
6. 界面文案是硬编码中文，未接 Qt 翻译文件。

## 9. Issue #7 验收对照

| Issue 要求 | 实现 / 证据 |
| --- | --- |
| 明确显示书目种数与馆藏册数，并标明是否受筛选影响 | 图书管理页顶部 `statsLabel`，四段文案（范围 · 种数 · 册数 · 筛选影响），含已下架且无关键字时为"全馆 · N 种 · M 册 · 统计未受筛选影响" |
| 包含下架书目时千册库显示 68 种、1,000 册 | `thousandCopyDatasetShows68Kinds1000Copies` 用例；截图见 `docs/images/catalog.png` |
| 长书名 / 作者 / 借阅编号可查看完整内容 | 所有书名、作者、编号单元格 tooltip 为完整文本；借阅记录编号、书名、读者、时间均有 tooltip；图书可双击进入编辑对话框 |
| 重复编号、总量低于已借、有未还记录下架均有明确反馈 | 服务层用例 `addBookRejectsDuplicateCodeIgnoringCase`、`totalBelowBorrowedIsRejected`、`deactivateBlockedWhileLoanOpen`；界面状态栏 + 弹窗 |
| 下架后历史借阅仍可查 | `deactivateAfterReturnKeepsHistory`（loans 行保留、管理员仍可取书）；借阅页数据源为 `listLoans` |
