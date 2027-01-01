#ifndef NW4HBM_UT_LIST_H
#define NW4HBM_UT_LIST_H

#include <stddef.h>

#include "types.h"

// Lists of objects of any type. `offset` is the position of the `Link` inside the objects.

namespace nw4hbm {
namespace ut {

struct List {
    void* first;
    void* last;
    u16 count;
    u16 offset;
};

struct Link {
    void* previous;
    void* next;
};

void List_Init(List* list, u16 offset);
void List_Append(List* list, void* object);
void List_Prepend(List* list, void* object);
void List_Insert(List* list, void* target, void* object); // Before `target`, or at the end when it is NULL
void List_Remove(List* list, void* object);

// With NULL, the first and the last ones
void* List_GetNext(const List* list, const void* object);
void* List_GetPrev(const List* list, const void* object);

void* List_GetNth(const List* list, u16 index);

inline u16 List_GetSize(const List* list) {
    return list->count;
}

inline void* List_GetFirst(const List* list) {
    return List_GetNext(list, NULL);
}

inline void* List_GetLast(const List* list) {
    return List_GetPrev(list, NULL);
}

} // namespace ut
} // namespace nw4hbm

#endif
