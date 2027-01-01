#include "revolution/bte_internal.h"

// The buffers of the stack. Each pool has buffers of one size, with a header and a number after the data that shows
// when something wrote past the end.

#define MAGIC 0xDDBADDBA

#define ERROR_EMPTY 0xFFF6
#define ERROR_TOO_LARGE 0xFFF7
#define ERROR_POOL_IN_USE 0xFFF8
#define ERROR_ENQUEUE_LINKED 0xFFF9
#define ERROR_SEND_LINKED 0xFFFA
#define ERROR_NO_TASK 0xFFFB
#define ERROR_FREE_LINKED 0xFFFC
#define ERROR_FREE_POOL 0xFFFD
#define ERROR_DAMAGED 0xFFFF

enum {
    STATE_FREE,
    STATE_ALLOCATED,
    STATE_QUEUED,
};

static void InitPool(u8 pool, u16 size, u16 count, void* data);
static void AddSorted(u8 pool);
static void RemoveSorted(u8 pool);

static void InitPool(u8 pool, u16 size, u16 count, void* data) {
    u16 i;
    u16 stride;
    GkiHeader* header;
    GkiHeader* prev = NULL;
    u32* magic;
    s32 alignedSize = size;
    GkiControl* control = &gGki.control;
    alignedSize = GKI_ALIGN(size);
    stride = alignedSize + GKI_EXTRA_SIZE;
    control->poolStarts[pool] = (u8*)data;
    control->poolEnds[pool] = (u8*)data + stride * count;
    control->poolStrides[pool] = stride;
    control->pools[pool].size = alignedSize;
    control->pools[pool].count = count;
    control->pools[pool].used = 0;
    control->pools[pool].maxUsed = 0;
    header = (GkiHeader*)data;
    control->pools[pool].first = header;
    for (i = 0; i < count; i++) {
        header->task = GKI_NO_TASK;
        header->pool = pool;
        header->state = STATE_FREE;
        magic = (u32*)((u8*)(header + 1) + alignedSize);
        *magic = MAGIC;
        prev = header;
        header = (GkiHeader*)((u8*)header + stride);
        prev->next = header;
    }
    prev->next = NULL;
    control->pools[pool].last = prev;
}

void gki_buffer_init(void) {
    u8 i;
    u8 task;
    u8 mailbox;
    GkiControl* control = &gGki.control;
    for (task = 0; task < GKI_TASKS; task++) {
        for (mailbox = 0; mailbox < GKI_MAILBOXES; mailbox++) {
            control->firstMessages[task][mailbox] = NULL;
            control->lastMessages[task][mailbox] = NULL;
        }
    }
    for (task = 0; task < GKI_POOLS; task++) {
        control->poolStarts[task] = NULL;
        control->poolEnds[task] = NULL;
        control->poolStrides[task] = 0;
        control->pools[task].first = NULL;
        control->pools[task].last = NULL;
        control->pools[task].size = 0;
        control->pools[task].count = 0;
        control->pools[task].used = 0;
        control->pools[task].maxUsed = 0;
    }
    control->restrictedPools = 0xFFF0;
    InitPool(0, 64, 48, control->buffers0);
    InitPool(1, 128, 26, control->buffers1);
    InitPool(2, GKI_COMMAND_SIZE, GKI_COMMAND_COUNT, control->buffers2);
    InitPool(3, GKI_ACL_SIZE, GKI_ACL_COUNT, control->buffers3);
    InitPool(4, 0x2000, 9, control->buffers4);
    for (i = 0; i < GKI_FIXED_POOLS; i++) {
        control->sortedPools[i] = i;
    }
    control->poolCount = GKI_FIXED_POOLS;
}

u8 GKI_set_pool_permission(u8 pool, u8 isRestricted) {
    GkiControl* control = &gGki.control;
    if (pool < GKI_POOLS) {
        if (isRestricted == GKI_RESTRICTED) {
            control->restrictedPools = control->restrictedPools | 1 << pool;
        } else {
            control->restrictedPools = control->restrictedPools & ~(1 << pool);
        }
        return GKI_SUCCESS;
    } else {
        return GKI_NO_POOL;
    }
}

static void AddSorted(u8 pool) {
    s32 i;
    s32 j;
    GkiControl* control = &gGki.control;
    for (i = 0; i < control->poolCount; i++) {
        if (control->pools[pool].size <= control->pools[control->sortedPools[i]].size) {
            break;
        }
    }
    for (j = control->poolCount; j > i; j--) {
        control->sortedPools[j] = control->sortedPools[j - 1];
    }
    control->sortedPools[i] = pool;
}

static void RemoveSorted(u8 pool) {
    GkiControl* control = &gGki.control;
    u8 i;
    for (i = 0; i < control->poolCount; i++) {
        if (pool == control->sortedPools[i]) {
            break;
        }
    }
    while (i < control->poolCount - 1) {
        control->sortedPools[i] = control->sortedPools[i + 1];
        i++;
    }
}

void GKI_init_q(BtQueue* queue) {
    queue->first = queue->last = NULL;
    queue->count = 0;
}

// The smallest free buffer with the size
void* GKI_getbuf(u16 size) {
    u8 i;
    GkiPool* pool;
    GkiHeader* header;
    GkiControl* control = &gGki.control;
    if (size == 0) {
        GKI_exception(ERROR_EMPTY, "getbuf: Size is zero");
        return NULL;
    }
    for (i = 0; i < control->poolCount; i++) {
        if (size <= control->pools[control->sortedPools[i]].size) {
            break;
        }
    }
    if (i == control->poolCount) {
        GKI_exception(ERROR_TOO_LARGE, "getbuf: Size is too big");
        return NULL;
    }
    GKI_disable();
    for (; i < control->poolCount; i++) {
        if (1 << control->sortedPools[i] & control->restrictedPools) {
            continue;
        }
        pool = &control->pools[control->sortedPools[i]];
        if (pool->used < pool->count) {
            header = pool->first;
            pool->first = header->next;
            if (!pool->first) {
                pool->last = NULL;
            }
            if (++pool->used > pool->maxUsed) {
                pool->maxUsed = pool->used;
            }
            GKI_enable();
            header->task = GKI_get_taskid();
            header->state = STATE_ALLOCATED;
            header->next = NULL;
            header->type = 0;
            return header + 1;
        }
    }
    GKI_enable();
    return NULL;
}

void* GKI_getpoolbuf(u8 index) {
    GkiPool* pool;
    GkiHeader* header;
    GkiControl* control = &gGki.control;
    if (index >= GKI_POOLS) {
        return NULL;
    }
    GKI_disable();
    pool = &control->pools[index];
    if (pool->used < pool->count) {
        header = pool->first;
        pool->first = header->next;
        if (!pool->first) {
            pool->last = NULL;
        }
        if (++pool->used > pool->maxUsed) {
            pool->maxUsed = pool->used;
        }
        GKI_enable();
        header->task = GKI_get_taskid();
        header->state = STATE_ALLOCATED;
        header->next = NULL;
        header->type = 0;
        return header + 1;
    }
    GKI_enable();
    return GKI_getbuf(control->pools[index].size);
}

void GKI_freebuf(void* buffer) {
    GkiPool* pool;
    GkiHeader* header;
    if (!buffer || gki_chk_buf_damage(buffer)) {
        GKI_exception(ERROR_DAMAGED, "Free - Buf Corrupted");
        return;
    }
    header = (GkiHeader*)buffer - 1;
    if (header->state != STATE_ALLOCATED) {
        GKI_exception(ERROR_FREE_LINKED, "Freeing Linked Buf");
        return;
    }
    if (header->pool >= GKI_POOLS) {
        GKI_exception(ERROR_FREE_POOL, "Bad Buf QId");
        return;
    }
    GKI_disable();
    pool = &gGki.control.pools[header->pool];
    if (pool->last) {
        pool->last->next = header;
    } else {
        pool->first = header;
    }
    pool->last = header;
    header->next = NULL;
    header->state = STATE_FREE;
    header->task = GKI_NO_TASK;
    if (pool->used > 0) {
        pool->used--;
    }
    GKI_enable();
}

u16 GKI_get_buf_size(void* buffer) {
    GkiHeader* header = (GkiHeader*)buffer - 1;
    if ((u32)header & 1) {
        return 0;
    }
    if (header->pool < GKI_POOLS) {
        return gGki.control.pools[header->pool].size;
    } else {
        return 0;
    }
}

u8 gki_chk_buf_damage(void* buffer) {
    u32* magic = (u32*)((u8*)buffer + GKI_get_buf_size(buffer));
    if ((u32)magic & 1) {
        return TRUE;
    }
    if (*magic == MAGIC) {
        return FALSE;
    }
    return TRUE;
}

void GKI_send_msg(u8 task, u8 mailbox, void* message) {
    GkiHeader* header;
    GkiControl* control = &gGki.control;
    if (task >= GKI_TASKS || mailbox >= GKI_MAILBOXES || control->isTaskReady[task] == FALSE) {
        GKI_exception(ERROR_NO_TASK, "Sending to unknown dest");
        GKI_freebuf(message);
        return;
    }
    if (gki_chk_buf_damage(message)) {
        GKI_exception(ERROR_DAMAGED, "Send - Buffer corrupted");
        return;
    }
    header = (GkiHeader*)message - 1;
    if (header->state != STATE_ALLOCATED) {
        GKI_exception(ERROR_SEND_LINKED, "Send - buffer linked");
        return;
    }
    GKI_disable();
    if (control->firstMessages[task][mailbox]) {
        control->lastMessages[task][mailbox]->next = header;
    } else {
        control->firstMessages[task][mailbox] = header;
    }
    control->lastMessages[task][mailbox] = header;
    header->next = NULL;
    header->state = STATE_QUEUED;
    header->task = task;
    GKI_enable();
    GKI_send_event(task, GKI_MAILBOX_EVENT(mailbox));
}

void* GKI_read_mbox(u8 mailbox) {
    u8 task = GKI_get_taskid();
    void* message = NULL;
    GkiHeader* header;
    if (task >= GKI_TASKS || mailbox >= GKI_MAILBOXES) {
        return NULL;
    }
    GKI_disable();
    if (gGki.control.firstMessages[task][mailbox]) {
        header = gGki.control.firstMessages[task][mailbox];
        gGki.control.firstMessages[task][mailbox] = header->next;
        header->next = NULL;
        header->state = STATE_ALLOCATED;
        message = header + 1;
    }
    GKI_enable();
    return message;
}

void GKI_enqueue(BtQueue* queue, void* buffer) {
    GkiHeader* header;
    if (gki_chk_buf_damage(buffer)) {
        GKI_exception(ERROR_DAMAGED, "Enqueue - Buffer corrupted");
        return;
    }
    header = (GkiHeader*)buffer - 1;
    if (header->state != STATE_ALLOCATED) {
        GKI_exception(ERROR_ENQUEUE_LINKED, "Eneueue - buf already linked");
        return;
    }
    GKI_disable();
    if (queue->first) {
        GkiHeader* last = (GkiHeader*)queue->last - 1;
        last->next = header;
    } else {
        queue->first = buffer;
    }
    queue->last = buffer;
    queue->count++;
    header->next = NULL;
    header->state = STATE_QUEUED;
    GKI_enable();
}

void GKI_enqueue_head(BtQueue* queue, void* buffer) {
    GkiHeader* header;
    if (gki_chk_buf_damage(buffer)) {
        GKI_exception(ERROR_DAMAGED, "Enqueue - Buffer corrupted");
        return;
    }
    header = (GkiHeader*)buffer - 1;
    if (header->state != STATE_ALLOCATED) {
        GKI_exception(ERROR_ENQUEUE_LINKED, "Eneueue head - buf already linked");
        return;
    }
    GKI_disable();
    if (queue->first) {
        header->next = (GkiHeader*)queue->first - 1;
        queue->first = buffer;
    } else {
        queue->first = buffer;
        queue->last = buffer;
        header->next = NULL;
    }
    queue->count++;
    header->state = STATE_QUEUED;
    GKI_enable();
}

void* GKI_dequeue(BtQueue* queue) {
    GkiHeader* header;
    GKI_disable();
    if (!queue || !queue->count) {
        GKI_enable();
        return NULL;
    }
    header = (GkiHeader*)queue->first - 1;
    if (header->next) {
        queue->first = (GkiHeader*)header->next + 1;
    } else {
        queue->first = NULL;
        queue->last = NULL;
    }
    queue->count--;
    header->next = NULL;
    header->state = STATE_ALLOCATED;
    GKI_enable();
    return (GkiHeader*)header + 1;
}

void* GKI_remove_from_queue(BtQueue* queue, void* buffer) {
    GkiHeader* prev;
    GkiHeader* header;
    GKI_disable();
    if (buffer == queue->first) {
        GKI_enable();
        return GKI_dequeue(queue);
    }
    header = (GkiHeader*)buffer - 1;
    prev = (GkiHeader*)queue->first - 1;
    for (; prev; prev = prev->next) {
        if (prev->next == header) {
            prev->next = header->next;
            if (buffer == queue->last) {
                queue->last = prev + 1;
            }
            queue->count--;
            header->next = NULL;
            header->state = STATE_ALLOCATED;
            GKI_enable();
            return buffer;
        }
    }
    GKI_enable();
    return NULL;
}

void* GKI_getfirst(BtQueue* queue) {
    return queue->first;
}

void* GKI_getnext(void* buffer) {
    GkiHeader* header = (GkiHeader*)buffer - 1;
    if (header->next) {
        return (GkiHeader*)header->next + 1;
    } else {
        return NULL;
    }
}

u8 GKI_queue_is_empty(BtQueue* queue) {
    return queue->count == 0;
}

// The buffer that has the address
void* GKI_find_buf_start(void* data) {
    u16 i;
    u16 stride;
    u32 offset;
    GkiControl* control = &gGki.control;
    u8* address = data;
    for (i = 0; i < GKI_POOLS; i++) {
        if (address > control->poolStarts[i] && address < control->poolEnds[i]) {
            offset = address - control->poolStarts[i];
            stride = control->poolStrides[i];
            offset = offset / stride * stride;
            return control->poolStarts[i] + offset + sizeof(GkiHeader);
        }
    }
    GKI_exception(ERROR_EMPTY, "GKI_get_buf_start:: bad addr");
    return NULL;
}

u8 GKI_create_pool(u16 size, u16 count, u8 isRestricted, void* data) {
    u8 i;
    u32 bytes;
    s32 alignedSize = size;
    GkiControl* control = &gGki.control;
    if (size > (u16)0xFFFF - GKI_EXTRA_SIZE) {
        return GKI_NO_POOL;
    }
    for (i = 0; i < GKI_POOLS; i++) {
        if (!control->poolStarts[i]) {
            break;
        }
    }
    if (i == GKI_POOLS) {
        return GKI_NO_POOL;
    }
    alignedSize = GKI_ALIGN(size);
    bytes = (alignedSize + GKI_EXTRA_SIZE) * count;
    if (!data) {
        data = GKI_os_malloc(bytes);
    }
    if (data) {
        InitPool(i, size, count, data);
        AddSorted(i);
        GKI_set_pool_permission(i, isRestricted);
        control->poolCount++;
        return i;
    } else {
        return GKI_NO_POOL;
    }
}

void GKI_delete_pool(u8 index) {
    GkiPool* pool;
    GkiControl* control = &gGki.control;
    if (index >= GKI_POOLS || !control->poolStarts[index]) {
        return;
    }
    GKI_disable();
    pool = &control->pools[index];
    if (pool->used == 0) {
        pool->size = 0;
        pool->count = 0;
        pool->used = 0;
        pool->maxUsed = 0;
        pool->first = NULL;
        pool->last = NULL;
        GKI_os_free(control->poolStarts[index]);
        control->poolStarts[index] = NULL;
        control->poolEnds[index] = NULL;
        control->poolStrides[index] = 0;
        RemoveSorted(index);
        control->poolCount--;
    } else {
        GKI_exception(ERROR_POOL_IN_USE, "Deleting bad pool");
    }
    GKI_enable();
}
