#include "revolution/mem/MEMInternal.h"
#include "stddef.h"

// Heaps that are not inside another heap
static MEMList sRootList;
static BOOL sRootListReady = FALSE;
static OSMutex sRootMutex;

static MEMHeapHead* findHeapIn(MEMList* list, const void* address) {
    MEMHeapHead* heap = NULL;

    while ((heap = (MEMHeapHead*)MEMGetNextListObject(list, heap)) != NULL) {
        if (addressOf(heap->start) <= addressOf(address) && addressOf(address) < addressOf(heap->end)) {
            MEMHeapHead* child = findHeapIn(&heap->children, address);

            if (child != NULL) {
                return child;
            }
            return heap;
        }
    }
    return NULL;
}

// The list a heap belongs to
static MEMList* findListOf(MEMHeapHead* heap) {
    MEMList* list = &sRootList;
    MEMHeapHead* parent = findHeapIn(&sRootList, heap);

    if (parent != NULL) {
        list = &parent->children;
    }
    return list;
}

void MEMiInitHeapHead(MEMHeapHead* heap, u32 signature, void* start, void* end, u16 options) {
    heap->signature = signature;
    heap->start = start;
    heap->end = end;
    heap->attributes.value = 0;
    setHeapOptions(heap, options);
    MEMInitList(&heap->children, offsetof(MEMHeapHead, link));

    if (!sRootListReady) {
        MEMInitList(&sRootList, offsetof(MEMHeapHead, link));
        OSInitMutex(&sRootMutex);
        sRootListReady = TRUE;
    }

    OSInitMutex(&heap->mutex);
    OSLockMutex(&sRootMutex);
    MEMAppendListObject(findListOf(heap), heap);
    OSUnlockMutex(&sRootMutex);
}

void MEMiFinalizeHeap(MEMHeapHead* heap) {
    OSLockMutex(&sRootMutex);
    MEMRemoveListObject(findListOf(heap), heap);
    OSUnlockMutex(&sRootMutex);
    heap->signature = 0;
}

MEMHeapHandle MEMFindContainHeap(const void* address) {
    return findHeapIn(&sRootList, address);
}
