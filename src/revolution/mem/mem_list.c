#include "revolution/mem.h"

#define LINK_OF(list, object) ((MEMLink*)((u32)(object) + (list)->offset))

void MEMInitList(MEMList* list, u16 offset) {
    list->first = NULL;
    list->last = NULL;
    list->count = 0;
    list->offset = offset;
}

static void setOnlyObject(MEMList* list, void* object) {
    MEMLink* link = LINK_OF(list, object);

    link->next = NULL;
    link->prev = NULL;
    list->first = object;
    list->last = object;
    list->count++;
}

void MEMAppendListObject(MEMList* list, void* object) {
    if (list->first == NULL) {
        setOnlyObject(list, object);
    } else {
        MEMLink* link = LINK_OF(list, object);

        link->prev = list->last;
        link->next = NULL;
        LINK_OF(list, list->last)->next = object;
        list->last = object;
        list->count++;
    }
}

void MEMRemoveListObject(MEMList* list, void* object) {
    MEMLink* link = LINK_OF(list, object);

    if (link->prev == NULL) {
        list->first = link->next;
    } else {
        LINK_OF(list, link->prev)->next = link->next;
    }

    if (link->next == NULL) {
        list->last = link->prev;
    } else {
        LINK_OF(list, link->next)->prev = link->prev;
    }

    link->prev = NULL;
    link->next = NULL;
    list->count--;
}

void* MEMGetNextListObject(MEMList* list, void* object) {
    if (object == NULL) {
        return list->first;
    }
    return LINK_OF(list, object)->next;
}
