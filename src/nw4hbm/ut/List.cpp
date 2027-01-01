#include "nw4hbm/ut_list.h"

namespace nw4hbm {
namespace ut {

#define GetLink(list, object) (reinterpret_cast<Link*>((u8*)(object) + (list)->offset))

void List_Init(List* list, u16 offset) {
    list->first = NULL;
    list->last = NULL;
    list->count = 0;
    list->offset = offset;
}

static void SetFirstObject(List* list, void* object) {
    Link* link = GetLink(list, object);
    link->next = NULL;
    link->previous = NULL;
    list->first = object;
    list->last = object;
    list->count++;
}

void List_Append(List* list, void* object) {
    if (list->first == NULL) {
        SetFirstObject(list, object);
        return;
    }
    Link* link = GetLink(list, object);
    link->previous = list->last;
    link->next = NULL;
    GetLink(list, list->last)->next = object;
    list->last = object;
    list->count++;
}

void List_Prepend(List* list, void* object) {
    if (list->first == NULL) {
        SetFirstObject(list, object);
        return;
    }
    Link* link = GetLink(list, object);
    link->previous = NULL;
    link->next = list->first;
    GetLink(list, list->first)->previous = object;
    list->first = object;
    list->count++;
}

void List_Insert(List* list, void* target, void* object) {
    if (target == NULL) {
        List_Append(list, object);
        return;
    }
    if (target == list->first) {
        List_Prepend(list, object);
        return;
    }
    Link* link = GetLink(list, object);
    void* previous = GetLink(list, target)->previous;
    Link* previousLink = GetLink(list, previous);
    link->previous = previous;
    link->next = target;
    previousLink->next = object;
    GetLink(list, target)->previous = object;
    list->count++;
}

void List_Remove(List* list, void* object) {
    Link* link = GetLink(list, object);
    if (link->previous == NULL) {
        list->first = link->next;
    } else {
        GetLink(list, link->previous)->next = link->next;
    }
    if (link->next == NULL) {
        list->last = link->previous;
    } else {
        GetLink(list, link->next)->previous = link->previous;
    }
    link->previous = NULL;
    link->next = NULL;
    list->count--;
}

void* List_GetNext(const List* list, const void* object) {
    if (object == NULL) {
        return list->first;
    }
    return GetLink(list, object)->next;
}

void* List_GetPrev(const List* list, const void* object) {
    if (object == NULL) {
        return list->last;
    }
    return GetLink(list, object)->previous;
}

void* List_GetNth(const List* list, u16 index) {
    int i = 0;
    void* object = NULL;
    while ((object = List_GetNext(list, object)) != NULL) {
        if (index == i) {
            return object;
        }
        i++;
    }
    return NULL;
}

} // namespace ut
} // namespace nw4hbm
