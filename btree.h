/* ============================================================
 * btree.h  ——  通用 B 树索引（阶数运行时可变）
 * 课设：文献管理系统用 B 树按“文献号”建立索引
 * 支持 3 阶到 8 阶
 * ============================================================ */
#ifndef BTREE_H
#define BTREE_H

#define MAXM 8          /* 本实现支持的最大阶数 */

#define OK        1
#define ERROR     0
#define TRUE      1
#define FALSE     0
#define OVERFLOW -2

typedef int Status;
typedef int KeyType;    /* 关键字类型：文献号 */

/* B 树结点：key[1..keynum] 存放关键字，ptr[0..keynum] 存放子树指针 */
typedef struct BTNode {
    int keynum;                     /* 结点中关键字的个数 */
    struct BTNode *parent;          /* 指向双亲结点 */
    KeyType key[MAXM + 1];          /* key[0] 不用，关键字按升序排列 */
    struct BTNode *ptr[MAXM + 1];   /* ptr[0..keynum] 有效 */
} BTNode, *BTree;

/* 全局阶数参数：g_m 为阶数，g_maxkey = m-1，g_minkey = ⌈m/2⌉-1 */
extern int g_m;
extern int g_maxkey;
extern int g_minkey;

Status InitBTree(BTree *T, int m);          /* 置阶数并建空树 */
int    SetOrder(int m);                     /* 只改阶数参数，返回是否合法 */
Status DestroyBTree(BTree *T);
BTNode *SearchBTree(BTree T, KeyType k, int *pos, int *found);
Status InsertBTree(BTree *T, KeyType k);
Status DeleteBTree(BTree *T, KeyType k);
void   TraverseBTree(BTree T);              /* 升序输出全部关键字 */
int    BTreeDepth(BTree T);
int    CountBTreeNodes(BTree T);
int    CountBTreeKeys(BTree T);
void   PrintBTree(BTree T);                 /* 凹入表输出（与教材示例一致） */
int    CheckBTree(BTree T);                 /* 校验 B 树性质，满足返回 1 */

/* 用新阶数重建索引：先销毁，再按 keys[0..n-1] 依次插入 */
Status RebuildBTree(BTree *T, int newm, const KeyType *keys, int n);

#endif
