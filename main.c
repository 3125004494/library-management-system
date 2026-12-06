/* ============================================================
 * main.c  ——  文献管理系统（课设）
 * 基本要求：入库 / 清除 / 借阅 / 归还 / 凹入表显示 B 树
 * 扩展要求：操作日志 / 按著者查 / 文献状态 / 预约 / 换阶重建索引
 * 用法：main            进入交互菜单
 *       main demo       按固定脚本演示全部功能（便于核对校验）
 * ============================================================ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "book.h"

static const char *ME   = "郑泽韩";
static const char *SID  = "3125004494";
static const char *CLS  = "软件工程4班";

static void Banner(void)
{
    printf("姓名：%s    学号：%s    班级：%s\n", ME, SID, CLS);
    printf("数据结构课程设计——文献管理系统（B 树索引，当前 %d 阶）\n", g_m);
    printf("============================================================\n");
}

static void Menu(void)
{
    printf("\n------------------ 功  能  菜  单 ------------------\n");
    printf("  1 新购入库        2 清除文献        3 借阅登记\n");
    printf("  4 归还登记        5 预约借阅        6 显示 B 树索引\n");
    printf("  7 按著者查询      8 文献状态        9 文献清单\n");
    printf(" 10 重建索引(换阶) 11 查看操作日志    0 保存并退出\n");
    printf("---------------------------------------------------\n");
    printf("请选择功能：");
}

static void ShowTree(void)
{
    printf("  以文献号为关键字的 %d 阶 B 树（凹入表，缩进表示层次）：\n", g_m);
    PrintBTree(g_index);
    printf("  关键字个数 %d，结点个数 %d，深度 %d，B 树性质校验：%s\n",
           CountBTreeKeys(g_index), CountBTreeNodes(g_index), BTreeDepth(g_index),
           CheckBTree(g_index) ? "通过" : "失败");
    printf("  升序关键字：");
    TraverseBTree(g_index);
    printf("\n");
}

static void ShowLog(void)
{
    FILE *fp = fopen(LOG_FILE, "r");
    char line[256];
    if (fp == NULL) { printf("  暂无日志（%s 不存在）。\n", LOG_FILE); return; }
    printf("  ------ %s 最近记录 ------\n", LOG_FILE);
    while (fgets(line, sizeof(line), fp) != NULL) printf("  %s", line);
    fclose(fp);
}

/* ---------------- 演示脚本 ---------------- */
static void Demo(void)
{
    int i;
    static const int ids[12] = {101, 102, 103, 104, 105, 106,
                                107, 108, 109, 110, 111, 112};
    static const char *names[12] = {
        "数据结构(C语言版)", "计算机操作系统", "计算机网络", "数据库系统概论",
        "编译原理", "软件工程导论", "离散数学", "计算机组成原理",
        "算法导论", "人工智能导论", "数字逻辑", "汇编语言"
    };
    static const char *authors[12] = {
        "严蔚敏", "汤小丹", "谢希仁", "王珊", "陈火旺", "张海藩",
        "屈婉玲", "唐朔飞", "Cormen", "王万良", "阎石", "王爽"
    };
    static const int qty[12] = {1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2};

    Banner();
    printf("\n===== 1. 新购入库（连续登记 12 种文献） =====\n");
    for (i = 0; i < 12; i++) AddBook(ids[i], names[i], authors[i], qty[i]);

    printf("\n===== 2. 同一文献再次入库（总库存与现存量都增加） =====\n");
    AddBook(101, names[0], authors[0], 2);

    printf("\n===== 3. 用 3 阶 B 树显示文献号索引 =====\n");
    ShowTree();

    printf("\n===== 4. 借阅登记 =====\n");
    BorrowBook(101, "S2023001", 30);
    BorrowBook(102, "S2023002", 30);
    BorrowBook(103, "S2023003", 15);
    BorrowBook(103, "S2023004", 15);
    BorrowBook(101, "S2023001", 30);          /* 重复借同一本 */
    BorrowBook(999, "S2023005", 30);          /* 文献号不存在 */

    printf("\n===== 5. 文献状态（含最早到期的借阅者） =====\n");
    ShowStatus(101);
    ShowStatus(103);

    printf("\n===== 6. 归还登记 =====\n");
    ReturnBook(101, "S2023001");
    ReturnBook(101, "S2023010");              /* 没借过却来还 */
    ReturnBook(102, "S2023002");

    printf("\n===== 7. 预约借阅（现存量 0 时排队，归还后自动分配） =====\n");
    ReserveBook(103, "S2023006");
    ReserveBook(103, "S2023007");
    ReserveBook(102, "S2023008");             /* 有库存，无需预约 */
    ReturnBook(103, "S2023003");
    ReturnBook(103, "S2023004");

    printf("\n===== 8. 按著者查询（模糊匹配） =====\n");
    ListByAuthor("严");
    ListByAuthor("王");

    printf("\n===== 9. 清除文献 =====\n");
    RemoveBook(103);                          /* 还有 2 本在借，应被拒绝 */
    RemoveBook(112);
    RemoveBook(105);
    RemoveBook(999);

    printf("\n===== 10. 清除后的索引 =====\n");
    ShowTree();

    printf("\n===== 11. 换成 5 阶 B 树重建索引（扩展要求） =====\n");
    RebuildIndex(5);
    ShowTree();

    printf("\n===== 12. 文献清单 =====\n");
    ListAll();

    printf("\n===== 13. 操作日志（log.txt） =====\n");
    ShowLog();

    SaveBooks();
    printf("\n演示结束：books.txt / loans.txt / log.txt 已写入当前目录。\n");
    printf("请按任意键继续...");
    fflush(stdout);
    getchar();
}

/* ---------------- 交互菜单 ---------------- */
static int ReadInt(const char *prompt)
{
    char buf[64];
    printf("%s", prompt);
    if (fgets(buf, sizeof(buf), stdin) == NULL) return 0;
    return atoi(buf);
}

static void ReadStr(const char *prompt, char *out, int size)
{
    char buf[256];
    size_t n;
    printf("%s", prompt);
    if (fgets(buf, sizeof(buf), stdin) == NULL) { out[0] = '\0'; return; }
    buf[strcspn(buf, "\r\n")] = '\0';
    n = strlen(buf);
    if (n >= (size_t)size - 1) n = (size_t)size - 1;
    memcpy(out, buf, n);
    out[n] = '\0';
}

static void Interactive(void)
{
    char cert[MAXCERT], name[MAXNAME], author[MAXAUTH];
    int id, n, m, quit = 0;

    LoadBooks();
    Banner();
    printf("已从 %s 读入 %d 种文献。\n", BOOK_FILE, BookCount());

    while (!quit) {
        Menu();
        switch (ReadInt("")) {
        case 1:
            id = ReadInt("  文献号：");
            ReadStr("  文献名：", name, sizeof(name));
            ReadStr("  著  者：", author, sizeof(author));
            n = ReadInt("  入库数量：");
            AddBook(id, name, author, n);
            break;
        case 2:
            id = ReadInt("  要清除的文献号：");
            RemoveBook(id);
            break;
        case 3:
            id = ReadInt("  文献号：");
            ReadStr("  借阅者证件号：", cert, sizeof(cert));
            n = ReadInt("  借期（天，直接回车为 30）：");
            BorrowBook(id, cert, n <= 0 ? LOAN_DAYS : n);
            break;
        case 4:
            id = ReadInt("  文献号：");
            ReadStr("  借阅者证件号：", cert, sizeof(cert));
            ReturnBook(id, cert);
            break;
        case 5:
            id = ReadInt("  文献号：");
            ReadStr("  预约者证件号：", cert, sizeof(cert));
            ReserveBook(id, cert);
            break;
        case 6:
            ShowTree();
            break;
        case 7:
            ReadStr("  著者姓名（可只输入姓氏）：", author, sizeof(author));
            ListByAuthor(author);
            break;
        case 8:
            id = ReadInt("  文献号：");
            ShowStatus(id);
            break;
        case 9:
            ListAll();
            break;
        case 10:
            m = ReadInt("  新的阶数（3~8）：");
            RebuildIndex(m);
            break;
        case 11:
            ShowLog();
            break;
        case 0:
            if (SaveBooks()) printf("  已保存到 %s / %s，再见。\n", BOOK_FILE, LOAN_FILE);
            else printf("  保存失败。\n");
            quit = 1;
            break;
        default:
            printf("  输入无效，请输入 0~11 之间的功能号。\n");
            break;
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "demo") == 0) {
        BooksInit();
        Demo();
        DestroyBTree(&g_index);
        return 0;
    }
    BooksInit();
    Interactive();
    DestroyBTree(&g_index);
    return 0;
}
