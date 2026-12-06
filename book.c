/* ============================================================
 * book.c  ——  文献管理系统的数据层实现
 * 覆盖题目基本要求 5 项功能与扩展要求 5 项功能
 * ============================================================ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "book.h"

Book  g_books[MAXBOOK];
int   g_bookCount = 0;
BTree g_index = NULL;

/* ---------------- 日期工具 ---------------- */

static long DaysFromCivil(int y, unsigned m, unsigned d)
{
    long era, doe;
    unsigned yoe, doy;
    y -= (m <= 2);
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = (unsigned)(y - era * 400);
    doy = (153u * (m + (m > 2 ? (unsigned)-3 : 9)) + 2) / 5u + d - 1;
    doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097L + (long)doe - 719468L;
}

static void CivilFromDays(long z, int *yy, unsigned *mm, unsigned *dd)
{
    long era;
    unsigned doe, yoe, doy, mp, d, m;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = (unsigned)(z - era * 146097);
    yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    mp  = (5u * doy + 2u) / 153u;
    d   = doy - (153u * mp + 2u) / 5u + 1u;
    m   = mp + (mp < 10u ? 3u : (unsigned)-9);
    *yy = (int)yoe + (int)era * 400 + (int)(m <= 2u);
    *mm = m;
    *dd = d;
}

long Today(void)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    return DaysFromCivil(lt->tm_year + 1900, (unsigned)lt->tm_mon + 1,
                         (unsigned)lt->tm_mday);
}

void DateString(long ord, char *buf, int size)
{
    int y;
    unsigned m, d;
    CivilFromDays(ord, &y, &m, &d);
    snprintf(buf, (size_t)size, "%04d-%02u-%02u", y, m, d);
}

/* ---------------- 操作日志（扩展要求 1） ---------------- */

void Log(const char *fmt, ...)
{
    FILE *fp = fopen(LOG_FILE, "a");
    va_list ap;
    time_t t;
    struct tm *lt;
    if (fp == NULL) return;
    t = time(NULL);
    lt = localtime(&t);
    fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] ",
            lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
            lt->tm_hour, lt->tm_min, lt->tm_sec);
    va_start(ap, fmt);
    vfprintf(fp, fmt, ap);
    va_end(ap);
    fputc('\n', fp);
    fclose(fp);
}

/* ---------------- 基础操作 ---------------- */

void BooksInit(void)
{
    int i;
    for (i = 0; i < MAXBOOK; i++) {
        memset(&g_books[i], 0, sizeof(Book));
        g_books[i].used = 0;
    }
    g_bookCount = 0;
    InitBTree(&g_index, 3);        /* 题目要求：3 阶 B 树索引 */
}

/* 按文献号取记录：先用 B 树索引判断关键字是否存在（O(log_m n)），
 * 再在定长记录表里定位下标（最多 200 项，代价可忽略）。
 * 之所以不把记录指针直接存进 B 树，是为了让索引结点与记录表解耦，
 * 便于“换阶重建索引”时只重建关键字。 */
Book *FindBook(int id)
{
    int pos, found;
    int i;
    if (g_index == NULL) return NULL;
    SearchBTree(g_index, id, &pos, &found);
    if (!found) return NULL;
    for (i = 0; i < MAXBOOK; i++)
        if (g_books[i].used && g_books[i].id == id) return &g_books[i];
    return NULL;
}

int BookCount(void)
{
    int i, n = 0;
    for (i = 0; i < MAXBOOK; i++) if (g_books[i].used) n++;
    return n;
}

static Book *NewBookSlot(void)
{
    int i;
    for (i = 0; i < MAXBOOK; i++)
        if (!g_books[i].used) return &g_books[i];
    return NULL;
}

static void FreeChain(Book *b)
{
    LoanRec *p = b->loans, *q;
    ResRec *r = b->resHead, *s;
    while (p) { q = p->next; free(p); p = q; }
    while (r) { s = r->next; free(r); r = s; }
    b->loans = NULL;
    b->resHead = b->resTail = NULL;
}

/* 新购入库：已有则只增加总库存与现存量 */
Status AddBook(int id, const char *name, const char *author, int n)
{
    Book *b;
    if (id <= 0) { printf("  入库失败：文献号必须为正整数。\n"); return ERROR; }
    if (n <= 0)  { printf("  入库失败：入库数量必须大于 0。\n"); return ERROR; }

    b = FindBook(id);
    if (b != NULL) {
        b->total += n;
        b->stock += n;
        printf("  文献号 %d《%s》已在库中，总库存 %d，现存量 %d。\n",
               id, b->name, b->total, b->stock);
        Log("入库(增量) 文献号=%d 数量=%d 现有库存=%d", id, n, b->stock);
        return OK;
    }
    b = NewBookSlot();
    if (b == NULL) { printf("  入库失败：文献记录表已满（最多 %d 种）。\n", MAXBOOK); return OVERFLOW; }

    memset(b, 0, sizeof(Book));
    b->id = id;
    snprintf(b->name, sizeof(b->name), "%s", name);
    snprintf(b->author, sizeof(b->author), "%s", author);
    b->total = b->stock = n;
    b->used = 1;
    g_bookCount++;

    if (InsertBTree(&g_index, id) != OK) {
        b->used = 0;
        g_bookCount--;
        printf("  入库失败：索引插入失败（内存不足？）。\n");
        return OVERFLOW;
    }
    printf("  入库成功：文献号 %d《%s》著者 %s，总库存 %d。\n",
           id, b->name, b->author, b->total);
    Log("入库 文献号=%d 名称=%s 著者=%s 数量=%d", id, b->name, b->author, n);
    return OK;
}

/* 清除：还有在借或有人预约时不允许注销 */
Status RemoveBook(int id)
{
    Book *b = FindBook(id);
    if (b == NULL) { printf("  清除失败：文献号 %d 不存在。\n", id); return ERROR; }
    if (b->loans != NULL) {
        printf("  清除失败：《%s》还有 %d 本在借，请先归还。\n",
               b->name, b->total - b->stock);
        return ERROR;
    }
    if (b->resHead != NULL) {
        printf("  清除失败：《%s》还有读者在预约，请先处理预约。\n", b->name);
        return ERROR;
    }
    if (DeleteBTree(&g_index, id) != OK) {
        printf("  清除失败：从索引中删除文献号 %d 出错。\n", id);
        return ERROR;
    }
    FreeChain(b);
    b->used = 0;
    g_bookCount--;
    printf("  清除成功：文献号 %d 已从系统注销（索引同步删除）。\n", id);
    Log("清除 文献号=%d 名称=%s", id, b->name);
    return OK;
}

/* 借阅：现存量大于 0 才借得出去 */
Status BorrowBook(int id, const char *cert, int days)
{
    Book *b = FindBook(id);
    LoanRec *r;
    char buf[16];
    if (b == NULL) { printf("  借阅失败：文献号 %d 不存在。\n", id); return ERROR; }
    if (cert == NULL || cert[0] == '\0') { printf("  借阅失败：证件号不能为空。\n"); return ERROR; }
    if (days <= 0) days = LOAN_DAYS;
    if (b->stock <= 0) {
        printf("  借阅失败：《%s》现存量 0，请先预约（功能 5）。\n", b->name);
        return ERROR;
    }
    for (r = b->loans; r != NULL; r = r->next)
        if (strcmp(r->cert, cert) == 0) {
            printf("  借阅失败：%s 已借有《%s》且尚未归还。\n", cert, b->name);
            return ERROR;
        }
    r = (LoanRec *)malloc(sizeof(LoanRec));
    if (r == NULL) return OVERFLOW;
    snprintf(r->cert, sizeof(r->cert), "%s", cert);
    r->due = Today() + days;
    r->next = b->loans;
    b->loans = r;
    b->stock--;
    DateString(r->due, buf, sizeof(buf));
    printf("  借阅成功：《%s》借给 %s，借期 %d 天，应于 %s 前归还，现存量 %d。\n",
           b->name, cert, days, buf, b->stock);
    Log("借阅 文献号=%d 证件=%s 借期=%d 到期=%s 现存=%d", id, cert, days, buf, b->stock);
    return OK;
}

/* 归还：有预约者时直接把书转给队首预约者，现存量不变 */
Status ReturnBook(int id, const char *cert)
{
    Book *b = FindBook(id);
    LoanRec *p, *prev = NULL;
    char buf[16];
    if (b == NULL) { printf("  归还失败：文献号 %d 不存在。\n", id); return ERROR; }
    if (cert == NULL || cert[0] == '\0') { printf("  归还失败：证件号不能为空。\n"); return ERROR; }

    for (p = b->loans; p != NULL; prev = p, p = p->next)
        if (strcmp(p->cert, cert) == 0) break;
    if (p == NULL) {
        printf("  归还失败：%s 并未借阅《%s》。\n", cert, b->name);
        return ERROR;
    }
    if (prev == NULL) b->loans = p->next; else prev->next = p->next;
    free(p);

    if (b->resHead != NULL) {                 /* 扩展要求 4：预约转借阅 */
        ResRec *q = b->resHead;
        LoanRec *n = (LoanRec *)malloc(sizeof(LoanRec));
        b->resHead = q->next;
        if (b->resHead == NULL) b->resTail = NULL;
        if (n != NULL) {
            snprintf(n->cert, sizeof(n->cert), "%s", q->cert);
            n->due = Today() + LOAN_DAYS;
            n->next = b->loans;
            b->loans = n;
            DateString(n->due, buf, sizeof(buf));
            printf("  《%s》已归还，按预约顺序直接分配给 %s，应于 %s 前归还。\n",
                   b->name, q->cert, buf);
            Log("归还并转预约 文献号=%d 归还者=%s 新借阅者=%s 到期=%s", id, cert, q->cert, buf);
        }
        free(q);
        {
            int left = 0;
            ResRec *t = b->resHead;
            while (t) { left++; t = t->next; }
            printf("  现存量保持 %d（未回库），预约队列还剩 %d 人。\n", b->stock, left);
        }
        return OK;
    }
    b->stock++;
    printf("  归还成功：《%s》已回库，现存量 %d。\n", b->name, b->stock);
    Log("归还 文献号=%d 证件=%s 现存=%d", id, cert, b->stock);
    return OK;
}

/* 预约：现存量不足时排队，同一证件不重复排队 */
Status ReserveBook(int id, const char *cert)
{
    Book *b = FindBook(id);
    ResRec *r, *e;
    int pos = 1;
    if (b == NULL) { printf("  预约失败：文献号 %d 不存在。\n", id); return ERROR; }
    if (cert == NULL || cert[0] == '\0') { printf("  预约失败：证件号不能为空。\n"); return ERROR; }
    if (b->stock > 0) {
        printf("  《%s》现存量 %d，可直接借阅，无需预约。\n", b->name, b->stock);
        return ERROR;
    }
    for (e = b->resHead; e != NULL; e = e->next, pos++)
        if (strcmp(e->cert, cert) == 0) {
            printf("  预约失败：%s 已在预约队列中（第 %d 位）。\n", cert, pos);
            return ERROR;
        }
    r = (ResRec *)malloc(sizeof(ResRec));
    if (r == NULL) return OVERFLOW;
    snprintf(r->cert, sizeof(r->cert), "%s", cert);
    r->next = NULL;
    if (b->resTail == NULL) b->resHead = b->resTail = r;
    else { b->resTail->next = r; b->resTail = r; }
    printf("  预约成功：《%s》已为 %s 排队，当前第 %d 位。\n", b->name, cert, pos);
    Log("预约 文献号=%d 证件=%s 排位=%d", id, cert, pos);
    return OK;
}

/* 汉字按 2 列宽计算，保证表格对齐（printf 的 %-20s 按字节计，中文会错位） */
static int DispWidth(const char *s)
{
    int w = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (*p < 0x80) { w += 1; p += 1; }
        else if ((*p >> 5) == 6) { w += 2; p += 2; }
        else if ((*p >> 4) == 14) { w += 2; p += 3; }
        else { w += 2; p += 4; }
    }
    return w;
}

static void PadPrint(const char *s, int width)
{
    int w = DispWidth(s), i;
    printf("%s", s);
    for (i = w; i < width; i++) putchar(' ');
}

/* 扩展要求 2：列出某著者的全部文献名 */
void ListByAuthor(const char *author)
{
    int i, n = 0;
    if (author == NULL || author[0] == '\0') { printf("  著者不能为空。\n"); return; }
    printf("  著者“%s”的文献：\n", author);
    printf("  "); PadPrint("文献号", 8); PadPrint("文献名", 30);
    PadPrint("总库存", 10); printf("现存量\n");
    for (i = 0; i < MAXBOOK; i++) {
        Book *b = &g_books[i];
        if (!b->used) continue;
        if (strstr(b->author, author) == NULL) continue;
        printf("  "); printf("%-8d", b->id);
        PadPrint(b->name, 30);
        printf("%-10d%-10d\n", b->total, b->stock);
        n++;
    }
    printf("  共 %d 种。\n", n);
}

/* 扩展要求 3：文献状态（全部信息 + 最早到期的借阅者证件） */
void ShowStatus(int id)
{
    Book *b = FindBook(id);
    LoanRec *p, *early = NULL;
    ResRec *r;
    char buf[16];
    int i = 0;
    if (b == NULL) { printf("  文献号 %d 不存在。\n", id); return; }
    printf("  ------ 文献状态 ------\n");
    printf("  文献号  ：%d\n", b->id);
    printf("  文献名  ：%s\n", b->name);
    printf("  著者    ：%s\n", b->author);
    printf("  总库存量：%d\n", b->total);
    printf("  现存量  ：%d\n", b->stock);
    printf("  在借数量：%d\n", b->total - b->stock);
    if (b->loans == NULL) {
        printf("  借阅记录：无\n");
    } else {
        printf("  借阅记录：\n");
        for (p = b->loans; p != NULL; p = p->next) {
            DateString(p->due, buf, sizeof(buf));
            printf("    %s  应还 %s\n", p->cert, buf);
            if (early == NULL || p->due < early->due) early = p;
        }
        DateString(early->due, buf, sizeof(buf));
        printf("  最早到期：%s（%s）\n", early->cert, buf);
    }
    if (b->resHead == NULL) {
        printf("  预约队列：无\n");
    } else {
        printf("  预约队列：");
        for (r = b->resHead; r != NULL; r = r->next) printf("%s%s", r->cert, r->next ? " -> " : "");
        printf("\n");
    }
    (void)i;
}

void ListAll(void)
{
    int i, n = 0;
    printf("  "); PadPrint("文献号", 8); PadPrint("文献名", 30);
    PadPrint("著者", 14); PadPrint("总库存", 10); printf("现存量\n");
    for (i = 0; i < MAXBOOK; i++) {
        Book *b = &g_books[i];
        if (!b->used) continue;
        printf("  "); printf("%-8d", b->id);
        PadPrint(b->name, 30);
        PadPrint(b->author, 14);
        printf("%-10d%-10d\n", b->total, b->stock);
        n++;
    }
    printf("  共 %d 种文献，索引中 %d 个关键字，索引深度 %d。\n",
           n, CountBTreeKeys(g_index), BTreeDepth(g_index));
}

/* ---------------- 文件存取 ---------------- */

int SaveBooks(void)
{
    FILE *fp = fopen(BOOK_FILE, "w");
    FILE *fl;
    int i;
    if (fp == NULL) { printf("  保存失败：无法写入 %s。\n", BOOK_FILE); return 0; }
    for (i = 0; i < MAXBOOK; i++) {
        Book *b = &g_books[i];
        if (!b->used) continue;
        fprintf(fp, "%d|%s|%s|%d|%d\n", b->id, b->name, b->author, b->total, b->stock);
    }
    fclose(fp);

    fl = fopen(LOAN_FILE, "w");
    if (fl == NULL) return 0;
    for (i = 0; i < MAXBOOK; i++) {
        Book *b = &g_books[i];
        LoanRec *p;
        if (!b->used) continue;
        for (p = b->loans; p != NULL; p = p->next)
            fprintf(fl, "%d|%s|%ld\n", b->id, p->cert, p->due);
    }
    fclose(fl);
    return 1;
}

int LoadBooks(void)
{
    FILE *fp = fopen(BOOK_FILE, "r");
    char line[256];
    int n = 0;
    if (fp == NULL) return 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *p1, *p2, *p3, *p4;
        int id, total, stock;
        Book *b;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        p1 = strchr(line, '|'); if (!p1) continue; *p1++ = '\0';
        p2 = strchr(p1, '|');   if (!p2) continue; *p2++ = '\0';
        p3 = strchr(p2, '|');   if (!p3) continue; *p3++ = '\0';
        p4 = strchr(p3, '|');   if (!p4) continue; *p4++ = '\0';
        id = atoi(line); total = atoi(p3); stock = atoi(p4);
        b = NewBookSlot();
        if (b == NULL) break;
        memset(b, 0, sizeof(Book));
        b->id = id;
        snprintf(b->name, sizeof(b->name), "%s", p1);
        snprintf(b->author, sizeof(b->author), "%s", p2);
        b->total = total; b->stock = stock; b->used = 1;
        if (InsertBTree(&g_index, id) == OK) { g_bookCount++; n++; }
        else { b->used = 0; }
    }
    fclose(fp);

    fp = fopen(LOAN_FILE, "r");
    if (fp != NULL) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            char *p1, *p2;
            Book *b;
            LoanRec *r;
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] == '\0') continue;
            p1 = strchr(line, '|'); if (!p1) continue; *p1++ = '\0';
            p2 = strchr(p1, '|');   if (!p2) continue; *p2++ = '\0';
            b = FindBook(atoi(line));
            if (b == NULL) continue;
            r = (LoanRec *)malloc(sizeof(LoanRec));
            if (r == NULL) continue;
            snprintf(r->cert, sizeof(r->cert), "%s", p1);
            r->due = atol(p2);
            r->next = b->loans;
            b->loans = r;
        }
        fclose(fp);
    }
    return n;
}

/* 扩展要求 5：改变 B 树阶数并重建索引 */
int RebuildIndex(int newm)
{
    KeyType keys[MAXBOOK];
    int i, n = 0;
    if (newm < 3 || newm > MAXM) {
        printf("  阶数必须在 3~%d 之间。\n", MAXM);
        return 0;
    }
    for (i = 0; i < MAXBOOK; i++)
        if (g_books[i].used) keys[n++] = g_books[i].id;
    if (RebuildBTree(&g_index, newm, keys, n) != OK) {
        printf("  重建索引失败。\n");
        return 0;
    }
    printf("  已用 %d 阶 B 树重建索引：%d 个关键字，%d 个结点，深度 %d。\n",
           newm, CountBTreeKeys(g_index), CountBTreeNodes(g_index), BTreeDepth(g_index));
    Log("重建索引 阶数=%d 关键字=%d", newm, n);
    return 1;
}
