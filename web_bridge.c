/* ============================================================
 * web_bridge.c  ——  文献管理系统 Web 本地桥接进程
 * 直接链接 book.c 与 btree.c，保留全部 C 业务规则与内存状态
 * 通过 stdin/stdout 行协议向 web_server.py 提供结构化 JSON
 * 编译：gcc -Wall -Wextra -std=c99 -O2 -o web_bridge.exe web_bridge.c book.c btree.c
 * ============================================================ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#define DUP_FD    _dup
#define DUP2_FD   _dup2
#define CLOSE_FD  _close
#define READ_FD   _read
#define FILENO_FP _fileno
#else
#include <unistd.h>
#define DUP_FD    dup
#define DUP2_FD   dup2
#define CLOSE_FD  close
#define READ_FD   read
#define FILENO_FP fileno
#endif

#include "book.h"

static FILE *g_proto = NULL;
static int   g_proto_fd = -1;

/* ---------------- JSON 序列化辅助 ---------------- */

static void json_str(FILE *fp, const char *s)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    fputc('"', fp);
    while (*p) {
        unsigned char c = *p++;
        switch (c) {
        case '"':  fputs("\\\"", fp); break;
        case '\\': fputs("\\\\", fp); break;
        case '\b': fputs("\\b", fp);  break;
        case '\f': fputs("\\f", fp);  break;
        case '\n': fputs("\\n", fp);  break;
        case '\r': fputs("\\r", fp);  break;
        case '\t': fputs("\\t", fp);  break;
        default:
            if (c < 0x20) fprintf(fp, "\\u%04x", (unsigned)c);
            else fputc((int)c, fp);
            break;
        }
    }
    fputc('"', fp);
}

static void trim_capture(char *buf)
{
    size_t len = strlen(buf);
    size_t start = 0;
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || buf[len - 1] == ' ')) {
        buf[--len] = '\0';
    }
    while (buf[start] == ' ' || buf[start] == '\n' || buf[start] == '\r') {
        start++;
    }
    if (start > 0) {
        memmove(buf, buf + start, len - start + 1);
    }
}

/* ---------------- stdout 捕获 ---------------- */

typedef struct {
    int read_fd;
} Capture;

static int capture_begin(Capture *cap)
{
    int pfd[2];
    cap->read_fd = -1;
#ifdef _WIN32
    if (_pipe(pfd, 16384, _O_BINARY) != 0) return 0;
#else
    if (pipe(pfd) != 0) return 0;
#endif
    fflush(stdout);
    if (DUP2_FD(pfd[1], FILENO_FP(stdout)) < 0) {
        CLOSE_FD(pfd[0]);
        CLOSE_FD(pfd[1]);
        return 0;
    }
    CLOSE_FD(pfd[1]);
    cap->read_fd = pfd[0];
    return 1;
}

static void capture_end(Capture *cap, char *buf, size_t size, int do_trim)
{
    size_t total = 0;
    if (size > 0) buf[0] = '\0';
    fflush(stdout);
    DUP2_FD(g_proto_fd, FILENO_FP(stdout));
    if (cap->read_fd >= 0) {
        while (total + 1 < size) {
            int n = (int)READ_FD(cap->read_fd, buf + total, (unsigned)(size - 1 - total));
            if (n <= 0) break;
            total += (size_t)n;
        }
        buf[total] = '\0';
        CLOSE_FD(cap->read_fd);
        cap->read_fd = -1;
    }
    if (do_trim) trim_capture(buf);
}

/* ---------------- 数据导出 ---------------- */

static int count_reservations(const Book *b)
{
    int c = 0;
    const ResRec *r = b->resHead;
    while (r) { c++; r = r->next; }
    return c;
}

static int count_loans(const Book *b)
{
    int c = 0;
    const LoanRec *p = b->loans;
    while (p) { c++; p = p->next; }
    return c;
}

static void write_book_json(FILE *fp, const Book *b, int with_detail)
{
    long today = Today();
    int res_cnt = count_reservations(b);
    int loan_cnt = count_loans(b);
    const LoanRec *p, *early = NULL;
    char date_buf[24];

    for (p = b->loans; p != NULL; p = p->next) {
        if (early == NULL || p->due < early->due) early = p;
    }

    fputc('{', fp);
    fprintf(fp, "\"id\":%d,\"name\":", b->id);
    json_str(fp, b->name);
    fputs(",\"author\":", fp);
    json_str(fp, b->author);
    fprintf(fp, ",\"total\":%d,\"stock\":%d,\"borrowed\":%d,\"loanCount\":%d,\"reservationCount\":%d",
            b->total, b->stock, b->total - b->stock, loan_cnt, res_cnt);

    fputs(",\"earliestDue\":", fp);
    if (early != NULL) {
        DateString(early->due, date_buf, sizeof(date_buf));
        fputs("{\"cert\":", fp);
        json_str(fp, early->cert);
        fputs(",\"due\":", fp);
        json_str(fp, date_buf);
        fprintf(fp, ",\"dueOrd\":%ld,\"overdue\":%s}",
                early->due, early->due < today ? "true" : "false");
    } else {
        fputs("null", fp);
    }

    if (with_detail) {
        const ResRec *r;
        int first = 1;
        fputs(",\"loans\":[", fp);
        for (p = b->loans; p != NULL; p = p->next) {
            if (!first) fputc(',', fp);
            first = 0;
            DateString(p->due, date_buf, sizeof(date_buf));
            fputs("{\"cert\":", fp);
            json_str(fp, p->cert);
            fputs(",\"due\":", fp);
            json_str(fp, date_buf);
            fprintf(fp, ",\"dueOrd\":%ld,\"overdue\":%s}",
                    p->due, p->due < today ? "true" : "false");
        }
        fputs("],\"reservations\":[", fp);
        first = 1;
        {
            int pos = 1;
            for (r = b->resHead; r != NULL; r = r->next, pos++) {
                if (!first) fputc(',', fp);
                first = 0;
                fprintf(fp, "{\"position\":%d,\"cert\":", pos);
                json_str(fp, r->cert);
                fputc('}', fp);
            }
        }
        fputc(']', fp);
    }

    fputc('}', fp);
}

static void write_btree_node(FILE *fp, const BTNode *node)
{
    int i;
    if (node == NULL) {
        fputs("null", fp);
        return;
    }
    fputs("{\"keys\":[", fp);
    for (i = 1; i <= node->keynum; i++) {
        if (i > 1) fputc(',', fp);
        fprintf(fp, "%d", node->key[i]);
    }
    fputs("],\"children\":[", fp);
    if (node->ptr[0] != NULL) {
        for (i = 0; i <= node->keynum; i++) {
            if (i > 0) fputc(',', fp);
            write_btree_node(fp, node->ptr[i]);
        }
    }
    fputs("]}", fp);
}

static void collect_sorted_keys(const BTNode *node, int *out, int *n)
{
    int i;
    if (node == NULL) return;
    for (i = 0; i <= node->keynum; i++) {
        if (node->ptr[i] != NULL) collect_sorted_keys(node->ptr[i], out, n);
        if (i < node->keynum) out[(*n)++] = node->key[i + 1];
    }
}

static void write_btree_json(FILE *fp)
{
    int keys[MAXBOOK];
    int key_n = 0, i;
    char indented[8192];
    Capture cap;

    collect_sorted_keys(g_index, keys, &key_n);
    if (capture_begin(&cap)) {
        PrintBTree(g_index);
        capture_end(&cap, indented, sizeof(indented), 0);
    } else {
        indented[0] = '\0';
    }

    fprintf(fp, "{\"order\":%d,\"maxKey\":%d,\"minKey\":%d,\"keyCount\":%d,\"nodeCount\":%d,\"depth\":%d,\"valid\":%s,\"keys\":[",
            g_m, g_maxkey, g_minkey,
            CountBTreeKeys(g_index), CountBTreeNodes(g_index), BTreeDepth(g_index),
            CheckBTree(g_index) ? "true" : "false");
    for (i = 0; i < key_n; i++) {
        if (i > 0) fputc(',', fp);
        fprintf(fp, "%d", keys[i]);
    }
    fputs("],\"root\":", fp);
    write_btree_node(fp, g_index);
    fputs(",\"indented\":", fp);
    json_str(fp, indented);
    fputc('}', fp);
}

static void write_summary_json(FILE *fp)
{
    int i, book_types = 0, total_copies = 0, available_copies = 0, borrowed_copies = 0, total_res = 0;
    for (i = 0; i < MAXBOOK; i++) {
        if (!g_books[i].used) continue;
        book_types++;
        total_copies += g_books[i].total;
        available_copies += g_books[i].stock;
        borrowed_copies += (g_books[i].total - g_books[i].stock);
        total_res += count_reservations(&g_books[i]);
    }
    fprintf(fp, "{\"bookTypes\":%d,\"maxBooks\":%d,\"totalCopies\":%d,\"availableCopies\":%d,\"borrowedCopies\":%d,\"reservationTotal\":%d,\"btreeOrder\":%d,\"btreeDepth\":%d,\"defaultLoanDays\":%d}",
            book_types, MAXBOOK, total_copies, available_copies, borrowed_copies, total_res,
            g_m, BTreeDepth(g_index), LOAN_DAYS);
}

static void write_books_array(FILE *fp, const char *author_filter)
{
    int keys[MAXBOOK];
    int key_n = 0, i, first = 1;
    collect_sorted_keys(g_index, keys, &key_n);
    fputc('[', fp);
    for (i = 0; i < key_n; i++) {
        Book *b = FindBook(keys[i]);
        if (b == NULL) continue;
        if (author_filter != NULL && author_filter[0] != '\0') {
            if (strstr(b->author, author_filter) == NULL) continue;
        }
        if (!first) fputc(',', fp);
        first = 0;
        write_book_json(fp, b, 0);
    }
    fputc(']', fp);
}

static void free_all_state(void)
{
    int i;
    for (i = 0; i < MAXBOOK; i++) {
        if (g_books[i].used) {
            LoanRec *p = g_books[i].loans, *q;
            ResRec *r = g_books[i].resHead, *s;
            while (p) { q = p->next; free(p); p = q; }
            while (r) { s = r->next; free(r); r = s; }
            g_books[i].loans = NULL;
            g_books[i].resHead = g_books[i].resTail = NULL;
        }
    }
    DestroyBTree(&g_index);
}

/* ---------------- 命令解析与分发 ---------------- */

static int split_tabs(char *line, char *fields[], int max_fields)
{
    int n = 0;
    char *p = line;
    while (n < max_fields) {
        fields[n++] = p;
        char *tab = strchr(p, '\t');
        if (!tab) break;
        *tab = '\0';
        p = tab + 1;
    }
    return n;
}

static int parse_strict_int(const char *s, int *out)
{
    char *end = NULL;
    long v;
    if (s == NULL || s[0] == '\0') return 0;
    v = strtol(s, &end, 10);
    if (end == s || *end != '\0') return 0;
    if (v < -2147483647L || v > 2147483647L) return 0;
    *out = (int)v;
    return 1;
}

static void send_error(const char *msg)
{
    fputs("{\"ok\":false,\"message\":", g_proto);
    json_str(g_proto, msg);
    fputs("}\n", g_proto);
    fflush(g_proto);
}

static void handle_line(char *line)
{
    char *f[8];
    int nf;
    char msg[2048];
    Capture cap;

    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0') return;

    nf = split_tabs(line, f, 8);

    if (strcmp(f[0], "LIST") == 0) {
        fputs("{\"ok\":true,\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs(",\"books\":", g_proto);
        write_books_array(g_proto, NULL);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "FIND_ID") == 0) {
        int id;
        Book *b;
        if (nf < 2 || !parse_strict_int(f[1], &id) || id <= 0) {
            send_error("文献号必须为正整数。");
            return;
        }
        b = FindBook(id);
        fputs("{\"ok\":true,\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs(",\"books\":[", g_proto);
        if (b != NULL) write_book_json(g_proto, b, 0);
        fputs("]}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "FIND_AUTHOR") == 0) {
        const char *q = (nf >= 2) ? f[1] : "";
        fputs("{\"ok\":true,\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs(",\"books\":", g_proto);
        write_books_array(g_proto, q);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "DETAIL") == 0) {
        int id;
        Book *b;
        if (nf < 2 || !parse_strict_int(f[1], &id) || id <= 0) {
            send_error("文献号必须为正整数。");
            return;
        }
        b = FindBook(id);
        if (b == NULL) {
            snprintf(msg, sizeof(msg), "文献号 %d 不存在。", id);
            send_error(msg);
            return;
        }
        fputs("{\"ok\":true,\"book\":", g_proto);
        write_book_json(g_proto, b, 1);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "ADD") == 0) {
        int id, qty;
        int existed;
        Status st;
        int saved = 1;
        Book *b;
        if (nf < 5 || !parse_strict_int(f[1], &id) || !parse_strict_int(f[4], &qty)) {
            send_error("参数格式错误：文献号与数量必须为整数。");
            return;
        }
        existed = (FindBook(id) != NULL);
        if (!existed && (f[2][0] == '\0' || f[3][0] == '\0')) {
            send_error("入库失败：新文献的文献名和作者不能为空。");
            return;
        }
        if (capture_begin(&cap)) {
            st = AddBook(id, f[2], f[3], qty);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            st = AddBook(id, f[2], f[3], qty);
            msg[0] = '\0';
        }
        if (st == OK) {
            saved = SaveBooks();
        }
        b = FindBook(id);
        fprintf(g_proto, "{\"ok\":%s,\"saved\":%s,\"existed\":%s,\"message\":",
                st == OK ? "true" : "false",
                saved ? "true" : "false",
                existed ? "true" : "false");
        json_str(g_proto, msg);
        if (b != NULL) {
            fputs(",\"book\":", g_proto);
            write_book_json(g_proto, b, 1);
        } else {
            fputs(",\"book\":null", g_proto);
        }
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "BORROW") == 0) {
        int id, days = LOAN_DAYS;
        Status st;
        int saved = 1;
        Book *b;
        if (nf < 3 || !parse_strict_int(f[1], &id)) {
            send_error("参数格式错误：文献号必须为整数。");
            return;
        }
        if (nf >= 4 && f[3][0] != '\0') {
            if (!parse_strict_int(f[3], &days) || days <= 0) {
                send_error("借阅失败：借期必须为正整数（天）。");
                return;
            }
        }
        if (capture_begin(&cap)) {
            st = BorrowBook(id, f[2], days);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            st = BorrowBook(id, f[2], days);
            msg[0] = '\0';
        }
        if (st == OK) {
            saved = SaveBooks();
        }
        b = FindBook(id);
        fprintf(g_proto, "{\"ok\":%s,\"saved\":%s,\"message\":",
                st == OK ? "true" : "false",
                saved ? "true" : "false");
        json_str(g_proto, msg);
        if (b != NULL) {
            fputs(",\"book\":", g_proto);
            write_book_json(g_proto, b, 1);
        } else {
            fputs(",\"book\":null", g_proto);
        }
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "RETURN") == 0) {
        int id;
        Status st;
        int saved = 1;
        Book *b;
        int had_res = 0;
        char next_cert[MAXCERT];
        char assigned_due[24];
        next_cert[0] = '\0';
        assigned_due[0] = '\0';

        if (nf < 3 || !parse_strict_int(f[1], &id)) {
            send_error("参数格式错误：文献号必须为整数。");
            return;
        }
        b = FindBook(id);
        if (b != NULL && b->resHead != NULL) {
            had_res = 1;
            snprintf(next_cert, sizeof(next_cert), "%s", b->resHead->cert);
        }
        if (capture_begin(&cap)) {
            st = ReturnBook(id, f[2]);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            st = ReturnBook(id, f[2]);
            msg[0] = '\0';
        }
        if (st == OK) {
            saved = SaveBooks();
            b = FindBook(id);
            if (had_res && b != NULL && b->loans != NULL && strcmp(b->loans->cert, next_cert) == 0) {
                DateString(b->loans->due, assigned_due, sizeof(assigned_due));
            }
        } else {
            b = FindBook(id);
        }
        fprintf(g_proto, "{\"ok\":%s,\"saved\":%s,\"assignedToReservation\":%s,\"assignedCert\":",
                st == OK ? "true" : "false",
                saved ? "true" : "false",
                (st == OK && had_res) ? "true" : "false");
        if (st == OK && had_res) json_str(g_proto, next_cert);
        else fputs("null", g_proto);
        fputs(",\"assignedDue\":", g_proto);
        if (st == OK && had_res && assigned_due[0] != '\0') json_str(g_proto, assigned_due);
        else fputs("null", g_proto);
        fputs(",\"message\":", g_proto);
        json_str(g_proto, msg);
        if (b != NULL) {
            fputs(",\"book\":", g_proto);
            write_book_json(g_proto, b, 1);
        } else {
            fputs(",\"book\":null", g_proto);
        }
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "RESERVE") == 0) {
        int id;
        Status st;
        Book *b;
        if (nf < 3 || !parse_strict_int(f[1], &id)) {
            send_error("参数格式错误：文献号必须为整数。");
            return;
        }
        if (capture_begin(&cap)) {
            st = ReserveBook(id, f[2]);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            st = ReserveBook(id, f[2]);
            msg[0] = '\0';
        }
        b = FindBook(id);
        fprintf(g_proto, "{\"ok\":%s,\"message\":", st == OK ? "true" : "false");
        json_str(g_proto, msg);
        if (b != NULL) {
            fputs(",\"book\":", g_proto);
            write_book_json(g_proto, b, 1);
        } else {
            fputs(",\"book\":null", g_proto);
        }
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "REMOVE") == 0) {
        int id;
        Status st;
        int saved = 1;
        Book *b;
        if (nf < 2 || !parse_strict_int(f[1], &id)) {
            send_error("参数格式错误：文献号必须为整数。");
            return;
        }
        if (capture_begin(&cap)) {
            st = RemoveBook(id);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            st = RemoveBook(id);
            msg[0] = '\0';
        }
        if (st == OK) {
            saved = SaveBooks();
        }
        b = FindBook(id);
        fprintf(g_proto, "{\"ok\":%s,\"saved\":%s,\"message\":",
                st == OK ? "true" : "false",
                saved ? "true" : "false");
        json_str(g_proto, msg);
        if (b != NULL) {
            fputs(",\"book\":", g_proto);
            write_book_json(g_proto, b, 1);
        } else {
            fputs(",\"book\":null", g_proto);
        }
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "BTREE") == 0) {
        fputs("{\"ok\":true,\"btree\":", g_proto);
        write_btree_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "REBUILD") == 0) {
        int newm, ok;
        if (nf < 2 || !parse_strict_int(f[1], &newm)) {
            send_error("阶数必须为 3~8 之间的整数。");
            return;
        }
        if (capture_begin(&cap)) {
            ok = RebuildIndex(newm);
            capture_end(&cap, msg, sizeof(msg), 1);
        } else {
            ok = RebuildIndex(newm);
            msg[0] = '\0';
        }
        fprintf(g_proto, "{\"ok\":%s,\"message\":", ok ? "true" : "false");
        json_str(g_proto, msg);
        fputs(",\"btree\":", g_proto);
        write_btree_json(g_proto);
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    if (strcmp(f[0], "RELOAD") == 0) {
        int loaded;
        free_all_state();
        BooksInit();
        loaded = LoadBooks();
        snprintf(msg, sizeof(msg), "已从磁盘重新加载 %d 种文献（运行期预约队列已清空，B 树恢复为 3 阶）。", loaded);
        fputs("{\"ok\":true,\"message\":", g_proto);
        json_str(g_proto, msg);
        fputs(",\"summary\":", g_proto);
        write_summary_json(g_proto);
        fputs(",\"books\":", g_proto);
        write_books_array(g_proto, NULL);
        fputs("}\n", g_proto);
        fflush(g_proto);
        return;
    }

    send_error("未知桥接命令。");
}

int main(void)
{
    char line[1024];

    g_proto_fd = DUP_FD(FILENO_FP(stdout));
    if (g_proto_fd < 0) return 1;
    g_proto = fdopen(g_proto_fd, "wb");
    if (g_proto == NULL) return 1;

    BooksInit();
    LoadBooks();

    fputs("{\"ok\":true,\"ready\":true,\"summary\":", g_proto);
    write_summary_json(g_proto);
    fputs("}\n", g_proto);
    fflush(g_proto);

    while (fgets(line, sizeof(line), stdin) != NULL) {
        if (strncmp(line, "QUIT", 4) == 0 && (line[4] == '\0' || line[4] == '\n' || line[4] == '\r')) {
            break;
        }
        handle_line(line);
    }

    free_all_state();
    fclose(g_proto);
    return 0;
}
