#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "utilities/template/vsf_list.h"

typedef struct slist_item_t {
    int id;
    vsf_slist_node_t node;
} slist_item_t;

static bool test_foreach_non_destructive(void)
{
    vsf_slist_t list;
    slist_item_t a = { .id = 1 };
    slist_item_t b = { .id = 2 };
    slist_item_t c = { .id = 3 };
    int seen[8] = { 0 };
    int steps = 0;

    vsf_slist_init(&list);
    vsf_slist_append(slist_item_t, node, &list, &a);
    vsf_slist_append(slist_item_t, node, &list, &b);
    vsf_slist_append(slist_item_t, node, &list, &c);

    vsf_slist_foreach(slist_item_t, node, &list, cur) {
        if (steps < 8) {
            seen[steps] = cur->id;
        }
        ++steps;
        if (steps >= 8) {
            break;
        }
    }

    if (steps != 3 || seen[0] != 1 || seen[1] != 2 || seen[2] != 3) {
        printf("FAIL slist_foreach non-destructive: steps=%d seen=[%d,%d,%d,%d] expected=3 [1,2,3]\n",
               steps, seen[0], seen[1], seen[2], seen[3]);
        return false;
    }
    printf("PASS slist_foreach non-destructive\n");
    return true;
}

static bool test_foreach_safe_remove(void)
{
    vsf_slist_t list;
    slist_item_t a = { .id = 10 };
    slist_item_t b = { .id = 20 };
    slist_item_t c = { .id = 30 };
    int seen[8] = { 0 };
    int steps = 0;

    vsf_slist_init(&list);
    vsf_slist_append(slist_item_t, node, &list, &a);
    vsf_slist_append(slist_item_t, node, &list, &b);
    vsf_slist_append(slist_item_t, node, &list, &c);

    vsf_slist_foreach(slist_item_t, node, &list, cur) {
        if (steps < 8) {
            seen[steps] = cur->id;
        }
        ++steps;
        vsf_slist_remove(slist_item_t, node, &list, cur);
        if (steps >= 8) {
            break;
        }
    }

    if (steps != 3 || seen[0] != 10 || seen[1] != 20 || seen[2] != 30 || !vsf_slist_is_empty(&list)) {
        printf("FAIL slist_foreach safe-remove: steps=%d seen=[%d,%d,%d] empty=%d\n",
               steps, seen[0], seen[1], seen[2], vsf_slist_is_empty(&list) ? 1 : 0);
        return false;
    }
    printf("PASS slist_foreach safe-remove\n");
    return true;
}

static bool test_foreach_empty_and_single(void)
{
    vsf_slist_t list;
    slist_item_t a = { .id = 7 };
    int steps = 0;

    vsf_slist_init(&list);
    vsf_slist_foreach(slist_item_t, node, &list, cur) {
        (void)cur;
        ++steps;
        if (steps >= 4) {
            break;
        }
    }
    if (steps != 0) {
        printf("FAIL slist_foreach empty: steps=%d expected=0\n", steps);
        return false;
    }

    vsf_slist_append(slist_item_t, node, &list, &a);
    int last_id = 0;
    vsf_slist_foreach(slist_item_t, node, &list, cur) {
        last_id = cur->id;
        ++steps;
        if (steps >= 4) {
            break;
        }
    }
    if (steps != 1 || last_id != 7) {
        printf("FAIL slist_foreach single: steps=%d last_id=%d expected=1/7\n", steps, last_id);
        return false;
    }
    printf("PASS slist_foreach empty and single\n");
    return true;
}

int main(void)
{
    bool ok = true;
    ok &= test_foreach_non_destructive();
    ok &= test_foreach_safe_remove();
    ok &= test_foreach_empty_and_single();
    return ok ? 0 : 1;
}
