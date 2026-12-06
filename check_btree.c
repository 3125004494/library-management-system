/* ============================================================
 * check_btree.c  ——  B 树索引的自检程序
 * 对 3~6 阶分别做 3000 次随机插入 / 删除，每一步都用
 * CheckBTree 校验结构，并与升序数组模型逐项比对查找结果
 * ============================================================ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "btree.h"

#define KEYMAX 400

static int Model[KEYMAX];
static int ModelN = 0;

static void ModelInsert(int k)
{
    int i = ModelN;
    while (i > 0 && Model[i - 1] > k) { Model[i] = Model[i - 1]; i--; }
    Model[i] = k;
    ModelN++;
}

static int ModelDelete(int k)
{
    int i;
    for (i = 0; i < ModelN; i++)
        if (Model[i] == k) {
            int j;
            for (j = i; j < ModelN - 1; j++) Model[j] = Model[j + 1];
            ModelN--;
            return 1;
        }
    return 0;
}

static int ModelHas(int k)
{
    int i;
    for (i = 0; i < ModelN; i++) if (Model[i] == k) return 1;
    return 0;
}

static void Collect(BTree T, int *buf, int *n)
{
    int i;
    if (T == NULL) return;
    for (i = 0; i <= T->keynum; i++) {
        if (T->ptr[i] != NULL) Collect(T->ptr[i], buf, n);
        if (i < T->keynum) buf[(*n)++] = T->key[i + 1];
    }
}

static int NextRand(unsigned *seed)
{
    *seed = (*seed * 1103515245u + 12345u) & 0x7fffffffu;
    return (int)(*seed >> 16) & 0x7fff;
}

static int RunOneOrder(int m, int steps, unsigned seed)
{
    BTree T = NULL;
    int i, bad = 0;
    int buf[KEYMAX];

    if (!SetOrder(m)) return 0;
    ModelN = 0;

    for (i = 0; i < steps; i++) {
        int k = 1 + NextRand(&seed) % 200;
        if (NextRand(&seed) % 2 == 0) {               /* 插入 */
            Status r = InsertBTree(&T, k);
            if (ModelHas(k)) {
                if (r != ERROR) { printf("  插入重复关键字 %d 未返回 ERROR\n", k); bad = 1; }
            } else {
                if (r != OK) { printf("  插入 %d 失败（返回 %d）\n", k, r); bad = 1; }
                else ModelInsert(k);
            }
        } else {                                      /* 删除 */
            Status r = DeleteBTree(&T, k);
            if (ModelHas(k)) {
                if (r != OK) { printf("  删除 %d 失败\n", k); bad = 1; }
                else ModelDelete(k);
            } else {
                if (r != ERROR) { printf("  删除不存在的 %d 未返回 ERROR\n", k); bad = 1; }
            }
        }
        if (!CheckBTree(T)) { printf("  第 %d 步后 B 树性质被破坏\n", i + 1); bad = 1; break; }
        if (CountBTreeKeys(T) != ModelN) {
            printf("  第 %d 步后关键字个数 %d ≠ 模型 %d\n", i + 1, CountBTreeKeys(T), ModelN);
            bad = 1; break;
        }
        {
            int n = 0, j;
            Collect(T, buf, &n);
            if (n != ModelN) { printf("  第 %d 步后中序序列长度不符\n", i + 1); bad = 1; break; }
            for (j = 0; j < n; j++)
                if (buf[j] != Model[j]) { printf("  第 %d 步后中序序列与模型不符\n", i + 1); bad = 1; break; }
            if (bad) break;
        }
        /* 每一步抽查一次查找 */
        {
            int pos, found;
            int q = 1 + NextRand(&seed) % 200;
            BTNode *p = SearchBTree(T, q, &pos, &found);
            (void)p;
            if (found != ModelHas(q)) { printf("  查找 %d 的结果与模型不符\n", q); bad = 1; break; }
        }
    }
    DestroyBTree(&T);
    return !bad;
}

int main(void)
{
    int m;
    printf("B 树索引随机自检：每阶 3000 次随机的插入/删除\n");
    for (m = 3; m <= 6; m++) {
        int ok = RunOneOrder(m, 3000, 20261220u + (unsigned)m);
        printf("  %d 阶：%s\n", m, ok ? "通过（结构性质、关键字个数、中序序列、查找结果全部正确）" : "失败");
        if (!ok) return 1;
    }
    printf("全部通过。\n");
    return 0;
}
