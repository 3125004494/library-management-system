/* ============================================================
 * book.h  ——  文献管理系统的数据层
 * 文献记录、借阅/预约链表、文件存取、操作日志
 * 索引统一用 btree.h 里的 B 树（关键字 = 文献号）
 * ============================================================ */
#ifndef BOOK_H
#define BOOK_H

#include "btree.h"

#define MAXBOOK  200     /* 最多文献种数 */
#define MAXNAME  64
#define MAXAUTH  48
#define MAXCERT  24
#define LOAN_DAYS 30     /* 默认借期（天） */

#define BOOK_FILE "books.txt"
#define LOAN_FILE "loans.txt"
#define LOG_FILE  "log.txt"

/* 借阅记录：谁借的、什么时候到期 */
typedef struct LoanRec {
    char cert[MAXCERT];
    long due;                 /* 到期日（自 1970-01-01 起的天数） */
    struct LoanRec *next;
} LoanRec;

/* 预约记录：现存量不足时排队 */
typedef struct ResRec {
    char cert[MAXCERT];
    struct ResRec *next;
} ResRec;

/* 文献记录 */
typedef struct {
    int  id;                  /* 文献号（B 树关键字） */
    char name[MAXNAME];       /* 文献名 */
    char author[MAXAUTH];     /* 著者 */
    int  total;               /* 总库存量 */
    int  stock;               /* 现存量 */
    LoanRec *loans;           /* 借阅记录链表 */
    ResRec  *resHead, *resTail; /* 预约队列（FIFO） */
    int  used;
} Book;

extern Book  g_books[MAXBOOK];
extern int   g_bookCount;
extern BTree g_index;          /* 文献号索引 */

/* 日期工具：把年月日与“天数序号”互相换算，便于比较与排序 */
long Today(void);
void DateString(long ord, char *buf, int size);

void Log(const char *fmt, ...);      /* 追加一条操作日志 */
void BooksInit(void);                /* 清空表与索引，建 3 阶 B 树 */
Book *FindBook(int id);
int   BookCount(void);

Status AddBook(int id, const char *name, const char *author, int n);
Status RemoveBook(int id);
Status BorrowBook(int id, const char *cert, int days);
Status ReturnBook(int id, const char *cert);
Status ReserveBook(int id, const char *cert);
void   ListByAuthor(const char *author);
void   ShowStatus(int id);
void   ListAll(void);

int  SaveBooks(void);
int  LoadBooks(void);
int  RebuildIndex(int newm);         /* 换成 newm 阶重建索引 */

#endif
