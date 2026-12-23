#include "revolution/os/OSAlloc.h"

#define CELL_HEADER 0x20
#define CELL_ALIGN 32
#define CELL_MIN 0x40

typedef struct Cell {
    struct Cell* prev;
    struct Cell* next;
    s32 size;
} Cell;

typedef struct HeapDesc {
    s32 size;
    Cell* free;
    Cell* allocated;
} HeapDesc;

volatile int __OSCurrHeap = -1;
static HeapDesc* HeapArray;

static Cell* ListPushFront(Cell* list, Cell* cell) {
    cell->next = list;
    cell->prev = NULL;
    if (list != NULL) {
        list->prev = cell;
    }
    return cell;
}

static Cell* ListUnlink(Cell* list, Cell* cell) {
    if (cell->next != NULL) {
        cell->next->prev = cell->prev;
    }
    if (cell->prev == NULL) {
        list = cell->next;
    } else {
        cell->prev->next = cell->next;
    }
    return list;
}

static Cell* DLInsert(Cell* list, Cell* cell) {
    Cell* before = NULL;
    Cell* after = list;

    while (after != NULL) {
        if (cell <= after) {
            break;
        }
        before = after;
        after = after->next;
    }

    cell->next = after;
    cell->prev = before;

    if (after != NULL) {
        after->prev = cell;
        if ((u8*)cell + cell->size == (u8*)after) {
            cell->size += after->size;
            cell->next = after = after->next;
            if (after != NULL) {
                after->prev = cell;
            }
        }
    }

    if (before != NULL) {
        before->next = cell;
        if ((u8*)before + before->size == (u8*)cell) {
            before->size += cell->size;
            before->next = after;
            if (after != NULL) {
                after->prev = before;
            }
        }
        return list;
    }
    return cell;
}

void* OSAllocFromHeap(int heap, u32 size) {
    HeapDesc* desc = &HeapArray[heap];
    Cell* cell;
    u32 rest;

    size = (size + CELL_HEADER + CELL_ALIGN - 1) & ~(CELL_ALIGN - 1);

    for (cell = desc->free; cell != NULL; cell = cell->next) {
        if ((s32)size <= cell->size) {
            break;
        }
    }

    if (cell == NULL) {
        return NULL;
    }

    rest = cell->size - size;
    if (rest < CELL_MIN) {
        desc->free = ListUnlink(desc->free, cell);
    } else {
        Cell* tail;
        cell->size = size;
        tail = (Cell*)((u8*)cell + size);
        tail->size = rest;
        tail->prev = cell->prev;
        tail->next = cell->next;
        if (tail->next != NULL) {
            tail->next->prev = tail;
        }
        if (tail->prev != NULL) {
            tail->prev->next = tail;
        } else {
            desc->free = tail;
        }
    }

    desc->allocated = ListPushFront(desc->allocated, cell);
    return (u8*)cell + CELL_HEADER;
}

void OSFreeToHeap(int heap, void* ptr) {
    Cell* cell = (Cell*)((u8*)ptr - CELL_HEADER);
    HeapDesc* desc = &HeapArray[heap];

    desc->allocated = ListUnlink(desc->allocated, cell);
    desc->free = DLInsert(desc->free, cell);
}
