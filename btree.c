/* ============================================================
 * btree.c  ——  通用 B 树索引（阶数运行时可变，3..MAXM）
 * 由实验报告“存储结构 1：链式存储”的实现改造而来：
 * 把编译期常量 M / MAXKEY / MINKEY 换成了运行期变量 g_m / g_maxkey /
 * g_minkey，从而同一份代码既能建 3 阶索引（题目基本要求），也能建
 * 4 阶以上索引（扩展要求 5）。
 * ============================================================ */
#include <stdio.h>
#include <stdlib.h>
#include "btree.h"

int g_m = 3;
int g_maxkey = 2;
int g_minkey = 1;

/* 设置阶数：m 阶 B 树每个结点最多 m 棵子树、m-1 个关键字 */
int SetOrder(int m)
{
    if (m < 3 || m > MAXM) return 0;
    g_m = m;
    g_maxkey = m - 1;
    g_minkey = (m + 1) / 2 - 1;
    return 1;
}

/* ---------------- 内部工具函数 ---------------- */

static BTNode *NewNode(void)
{
    int i;
    BTNode *p = (BTNode *)malloc(sizeof(BTNode));
    if (p == NULL) return NULL;
    p->keynum = 0;
    p->parent = NULL;
    for (i = 0; i <= MAXM; i++) {
        p->key[i] = 0;
        p->ptr[i] = NULL;
    }
    return p;
}

/* 在 p 的 key[i] 之后插入关键字 k，ap 为 k 的右子树（叶子插入时为 NULL） */
static void InsertInNode(BTNode *p, int i, KeyType k, BTNode *ap)
{
    int j;
    for (j = p->keynum; j > i; j--) {
        p->key[j + 1] = p->key[j];
        p->ptr[j + 1] = p->ptr[j];
    }
    p->key[i + 1] = k;
    p->ptr[i + 1] = ap;
    if (ap != NULL) ap->parent = p;
    p->keynum++;
}

/* 分裂关键字已满（= g_m）的结点 p：中间关键字由 *upKey 带回 */
static BTNode *SplitNode(BTNode *p, KeyType *upKey)
{
    int mid = (g_m + 1) / 2, j;
    BTNode *r = NewNode();
    if (r == NULL) return NULL;
    r->parent = p->parent;
    r->keynum = g_m - mid;
    for (j = 1; j <= r->keynum; j++) r->key[j] = p->key[mid + j];
    for (j = 0; j <= r->keynum; j++) {
        r->ptr[j] = p->ptr[mid + j];
        if (r->ptr[j] != NULL) r->ptr[j]->parent = r;
    }
    *upKey = p->key[mid];
    p->keynum = mid - 1;
    for (j = mid; j <= g_m; j++) {
        p->key[j] = 0;
        p->ptr[j] = NULL;
    }
    return r;
}

/* 删除 p 中第 i 个关键字及它右边的子树指针 ptr[i] */
static void DeleteKeyInNode(BTNode *p, int i)
{
    int n = p->keynum, j;
    for (j = i; j < n; j++) {
        p->key[j] = p->key[j + 1];
        p->ptr[j] = p->ptr[j + 1];
    }
    p->key[n] = 0;
    p->ptr[n] = NULL;
    p->keynum = n - 1;
}

/* 结点关键字个数不足（< g_minkey）时：先向兄弟借，借不到就合并 */
static void FixUnderflow(BTree *T, BTNode *p)
{
    int i, j;

    while (p != *T && p->keynum < g_minkey) {
        BTNode *par = p->parent;
        BTNode *left, *right;

        i = 0;
        while (i <= par->keynum && par->ptr[i] != p) i++;
        left  = (i > 0) ? par->ptr[i - 1] : NULL;
        right = (i < par->keynum) ? par->ptr[i + 1] : NULL;

        if (left != NULL && left->keynum > g_minkey) {
            /* 情形 1：向左兄弟借一个关键字（经父结点旋转） */
            for (j = p->keynum; j >= 1; j--) p->key[j + 1] = p->key[j];
            for (j = p->keynum; j >= 0; j--) p->ptr[j + 1] = p->ptr[j];
            p->key[1] = par->key[i];
            p->ptr[0] = left->ptr[left->keynum];
            if (p->ptr[0] != NULL) p->ptr[0]->parent = p;
            p->keynum++;
            par->key[i] = left->key[left->keynum];
            left->key[left->keynum] = 0;
            left->ptr[left->keynum] = NULL;
            left->keynum--;
        } else if (right != NULL && right->keynum > g_minkey) {
            /* 情形 2：向右兄弟借一个关键字 */
            p->keynum++;
            p->key[p->keynum] = par->key[i + 1];
            p->ptr[p->keynum] = right->ptr[0];
            if (p->ptr[p->keynum] != NULL) p->ptr[p->keynum]->parent = p;
            par->key[i + 1] = right->key[1];
            for (j = 1; j < right->keynum; j++) right->key[j] = right->key[j + 1];
            for (j = 0; j < right->keynum; j++) right->ptr[j] = right->ptr[j + 1];
            right->key[right->keynum] = 0;
            right->ptr[right->keynum] = NULL;
            right->keynum--;
        } else if (left != NULL) {
            /* 情形 3：与左兄弟合并，父结点的 key[i] 下移 */
            left->keynum++;
            left->key[left->keynum] = par->key[i];
            left->ptr[left->keynum] = p->ptr[0];
            if (p->ptr[0] != NULL) p->ptr[0]->parent = left;
            for (j = 1; j <= p->keynum; j++) {
                left->keynum++;
                left->key[left->keynum] = p->key[j];
                left->ptr[left->keynum] = p->ptr[j];
                if (p->ptr[j] != NULL) p->ptr[j]->parent = left;
            }
            free(p);
            DeleteKeyInNode(par, i);
        } else {
            /* 情形 4：只有右兄弟，把右兄弟并入 p */
            p->keynum++;
            p->key[p->keynum] = par->key[i + 1];
            p->ptr[p->keynum] = right->ptr[0];
            if (p->ptr[p->keynum] != NULL) p->ptr[p->keynum]->parent = p;
            for (j = 1; j <= right->keynum; j++) {
                p->keynum++;
                p->key[p->keynum] = right->key[j];
                p->ptr[p->keynum] = right->ptr[j];
                if (right->ptr[j] != NULL) right->ptr[j]->parent = p;
            }
            free(right);
            DeleteKeyInNode(par, i + 1);
        }
        p = par;   /* 父结点可能也下溢，继续向上调整 */
    }

    /* 根结点没有关键字：树降低一层，或整棵树变空 */
    if (*T != NULL && (*T)->keynum == 0) {
        BTNode *old = *T;
        if (old->ptr[0] != NULL) {
            *T = old->ptr[0];
            (*T)->parent = NULL;
        } else {
            *T = NULL;
        }
        free(old);
    }
}

/* ---------------- 基本操作 ---------------- */

Status InitBTree(BTree *T, int m)
{
    if (!SetOrder(m)) return ERROR;
    *T = NULL;
    return OK;
}

Status DestroyBTree(BTree *T)
{
    int i;
    if (*T == NULL) return OK;
    for (i = 0; i <= (*T)->keynum; i++)
        if ((*T)->ptr[i] != NULL) DestroyBTree(&(*T)->ptr[i]);
    free(*T);
    *T = NULL;
    return OK;
}

/* 查找关键字 k。找到：返回所在结点，*pos 为序号，*found=1；
 * 未找到：返回应插入的叶子结点，*pos 为插入位置的前一个序号，*found=0 */
BTNode *SearchBTree(BTree T, KeyType k, int *pos, int *found)
{
    BTNode *p = T, *q = NULL;
    while (p != NULL) {
        int i = p->keynum;
        while (i > 0 && k < p->key[i]) i--;
        *pos = i;
        if (i > 0 && k == p->key[i]) {
            *found = 1;
            return p;
        }
        q = p;
        p = p->ptr[i];
    }
    *found = 0;
    return q;
}

Status InsertBTree(BTree *T, KeyType k)
{
    int pos, found;
    BTNode *p;
    KeyType upKey;

    if (*T == NULL) {                             /* 空树：直接生成根结点 */
        p = NewNode();
        if (p == NULL) return OVERFLOW;
        p->keynum = 1;
        p->key[1] = k;
        *T = p;
        return OK;
    }

    p = SearchBTree(*T, k, &pos, &found);
    if (found) return ERROR;                      /* 关键字已存在 */

    InsertInNode(p, pos, k, NULL);

    while (p->keynum >= g_m) {                    /* 关键字个数达到 m，分裂 */
        BTNode *r = SplitNode(p, &upKey);
        if (r == NULL) return OVERFLOW;
        if (p->parent == NULL) {                  /* 根结点分裂，树高加 1 */
            BTNode *root = NewNode();
            if (root == NULL) return OVERFLOW;
            root->keynum = 1;
            root->key[1] = upKey;
            root->ptr[0] = p;  p->parent = root;
            root->ptr[1] = r;  r->parent = root;
            *T = root;
            return OK;
        } else {                                  /* 中间关键字上移到父结点 */
            BTNode *par = p->parent;
            int i = 0;
            while (i <= par->keynum && par->ptr[i] != p) i++;
            InsertInNode(par, i, upKey, r);
            p = par;
        }
    }
    return OK;
}

Status DeleteBTree(BTree *T, KeyType k)
{
    int pos, found;
    BTNode *p;

    if (*T == NULL) return ERROR;
    p = SearchBTree(*T, k, &pos, &found);
    if (!found) return ERROR;

    if (p->ptr[0] != NULL) {                      /* 内部结点：用前驱顶替 */
        BTNode *q = p->ptr[pos - 1];
        while (q->ptr[q->keynum] != NULL) q = q->ptr[q->keynum];
        p->key[pos] = q->key[q->keynum];
        p = q;
        pos = q->keynum;
    }

    DeleteKeyInNode(p, pos);
    FixUnderflow(T, p);
    return OK;
}

void TraverseBTree(BTree T)
{
    int i;
    if (T == NULL) return;
    for (i = 0; i <= T->keynum; i++) {
        if (T->ptr[i] != NULL) TraverseBTree(T->ptr[i]);
        if (i < T->keynum) printf("%d ", T->key[i + 1]);
    }
}

static void PrintNode(BTNode *p, int depth)
{
    int i;
    for (i = 0; i < depth; i++) printf("    ");
    for (i = 1; i <= p->keynum; i++)
        printf(i < p->keynum ? "%d," : "%d", p->key[i]);
    printf("\n");
    for (i = 0; i <= p->keynum; i++)
        if (p->ptr[i] != NULL) PrintNode(p->ptr[i], depth + 1);
}

/* 凹入表输出：先根，子结点缩进 4 格（与教材 133 页示例格式一致） */
void PrintBTree(BTree T)
{
    if (T == NULL) {
        printf("(空树)\n");
        return;
    }
    PrintNode(T, 0);
}

int BTreeDepth(BTree T)
{
    int i, maxd = 0, d;
    if (T == NULL) return 0;
    for (i = 0; i <= T->keynum; i++) {
        d = BTreeDepth(T->ptr[i]);
        if (d > maxd) maxd = d;
    }
    return maxd + 1;
}

int CountBTreeNodes(BTree T)
{
    int i, n = 0;
    if (T == NULL) return 0;
    for (i = 0; i <= T->keynum; i++) n += CountBTreeNodes(T->ptr[i]);
    return n + 1;
}

int CountBTreeKeys(BTree T)
{
    int i, n = 0;
    if (T == NULL) return 0;
    n = T->keynum;
    for (i = 0; i <= T->keynum; i++) n += CountBTreeKeys(T->ptr[i]);
    return n;
}

static int CheckSub(BTNode *p, int depth, int *leafDepth,
                    KeyType *prev, int *hasPrev, int isRoot)
{
    int i;
    if (isRoot) {
        if (p->keynum < 1 || p->keynum > g_maxkey) return 0;
    } else {
        if (p->keynum < g_minkey || p->keynum > g_maxkey) return 0;
    }
    if (p->ptr[0] == NULL) {
        if (*leafDepth == -1) *leafDepth = depth;
        else if (*leafDepth != depth) return 0;
    }
    for (i = 1; i <= p->keynum; i++) {
        if (i > 1 && !(p->key[i - 1] < p->key[i])) return 0;
        if (p->ptr[0] != NULL) {
            BTNode *c = p->ptr[i - 1];
            if (c == NULL || c->parent != p) return 0;
            if (!CheckSub(c, depth + 1, leafDepth, prev, hasPrev, 0)) return 0;
        }
        if (*hasPrev && !(*prev < p->key[i])) return 0;
        *prev = p->key[i];
        *hasPrev = 1;
    }
    if (p->ptr[0] != NULL) {
        BTNode *c = p->ptr[p->keynum];
        if (c == NULL || c->parent != p) return 0;
        if (!CheckSub(c, depth + 1, leafDepth, prev, hasPrev, 0)) return 0;
    }
    return 1;
}

int CheckBTree(BTree T)
{
    int leafDepth = -1, hasPrev = 0;
    KeyType prev = 0;
    if (T == NULL) return 1;
    return CheckSub(T, 0, &leafDepth, &prev, &hasPrev, 1);
}

Status RebuildBTree(BTree *T, int newm, const KeyType *keys, int n)
{
    int i;
    KeyType *tmp;
    if (newm < 3 || newm > MAXM) return ERROR;
    DestroyBTree(T);
    if (!SetOrder(newm)) return ERROR;
    tmp = (KeyType *)malloc((n > 0 ? n : 1) * sizeof(KeyType));
    if (tmp == NULL) return OVERFLOW;
    for (i = 0; i < n; i++) tmp[i] = keys[i];
    for (i = 0; i < n; i++)
        if (InsertBTree(T, tmp[i]) != OK) { free(tmp); return ERROR; }
    free(tmp);
    return OK;
}
