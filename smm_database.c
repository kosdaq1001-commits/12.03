#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct ListNode {
    void *object;
    struct ListNode *next;
} ListNode;

typedef struct {
    ListNode *head;
    ListNode *tail;
    ListNode *cursor;
    int cursorIndex;
    int length;
} List;

static List *lists;
static int listCount;

static List *getList(int index)
{
    return index >= 0 && index < listCount ? &lists[index] : NULL;
}

int smmdb_init(int count)
{
    if (lists != NULL || count <= 0 || (size_t)count > SIZE_MAX / sizeof *lists)
        return -1;
    lists = calloc((size_t)count, sizeof *lists);
    if (lists == NULL)
        return -1;
    listCount = count;
    return 0;
}

int smmdb_addTail(int index, void *object)
{
    List *list = getList(index);
    ListNode *node;

    if (list == NULL || object == NULL || list->length == INT_MAX)
        return -1;
    node = malloc(sizeof *node);
    if (node == NULL)
        return -1;

    node->object = object;
    node->next = NULL;
    if (list->tail != NULL)
        list->tail->next = node;
    else
        list->head = node;
    list->tail = node;
    ++list->length;
    return 0;
}

int smmdb_deleteData(int index, int position)
{
    List *list = getList(index);
    ListNode *previous = NULL;
    ListNode *node;

    if (list == NULL || position < 0 || position >= list->length)
        return -1;
    node = list->head;
    for (int i = 0; i < position; ++i) {
        previous = node;
        node = node->next;
    }

    if (previous == NULL)
        list->head = node->next;
    else
        previous->next = node->next;
    if (node == list->tail)
        list->tail = previous;
    list->cursor = NULL;
    --list->length;
    free(node->object);
    free(node);
    return 0;
}

int smmdb_len(int index)
{
    List *list = getList(index);
    return list == NULL ? 0 : list->length;
}

void *smmdb_getData(int index, int position)
{
    List *list = getList(index);

    if (list == NULL || position < 0 || position >= list->length)
        return NULL;
    if (list->cursor == NULL || position < list->cursorIndex) {
        list->cursor = list->head;
        list->cursorIndex = 0;
    }
    while (list->cursorIndex < position) {
        list->cursor = list->cursor->next;
        ++list->cursorIndex;
    }
    return list->cursor->object;
}

void smmdb_destroy(void)
{
    for (int i = 0; i < listCount; ++i) {
        while (lists[i].head != NULL)
            smmdb_deleteData(i, 0);
    }
    free(lists);
    lists = NULL;
    listCount = 0;
}
