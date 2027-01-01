#include "Runtime/NMWException.h"
#include "Runtime/arrays.h"
#include <exception>

// For each function with objects or with `catch` blocks, the compiler writes a table: for each range of its code, the
// list of actions to do when an exception passes by it. The linker makes the index of the tables.

typedef unsigned char ActionType;

#define ACTION_TYPE 0x7F
#define ACTION_LAST 0x80 // Of the list

enum {
    ACTION_END,
    ACTION_BRANCH,
    ACTION_DESTROY_LOCAL,
    ACTION_DESTROY_LOCAL_IF,
    ACTION_DESTROY_LOCAL_POINTER,
    ACTION_DESTROY_LOCAL_ARRAY,
    ACTION_DESTROY_BASE,
    ACTION_DESTROY_MEMBER,
    ACTION_DESTROY_MEMBER_IF,
    ACTION_DESTROY_MEMBER_ARRAY,
    ACTION_DELETE,
    ACTION_DELETE_IF,
    ACTION_CATCH,
    ACTION_IN_CATCH,
    ACTION_TERMINATE,
    ACTION_SPECIFICATION,
    ACTION_CATCH_LARGE,
};

// Some actions say where their object is: in a register (TRUE), or in the stack
#define FIRST_IN_REGISTER(flags) ((flags) >> 7)
#define SECOND_IN_REGISTER(flags) (((flags) >> 6) & 1)

typedef struct BranchAction {
    ActionType kind;
    unsigned char unused;
    unsigned short target; // From the start of the table
} BranchAction;

typedef struct DestroyLocalAction {
    ActionType kind;
    unsigned char unused;
    short object;
    void* destructor;
} DestroyLocalAction;

typedef struct DestroyLocalIfAction {
    ActionType kind;
    unsigned char flags;
    short condition;
    short object;
    void* destructor;
} DestroyLocalIfAction;

typedef struct DestroyLocalPointerAction {
    ActionType kind;
    unsigned char flags;
    short pointer;
    void* destructor;
} DestroyLocalPointerAction;

typedef struct DestroyLocalArrayAction {
    ActionType kind;
    unsigned char unused;
    short array;
    unsigned short count;
    unsigned short size;
    void* destructor;
} DestroyLocalArrayAction;

typedef struct DestroyMemberAction {
    ActionType kind;
    unsigned char flags;
    short object;
    long offset;
    void* destructor;
} DestroyMemberAction;

typedef struct DestroyMemberIfAction {
    ActionType kind;
    unsigned char flags;
    short condition;
    short object;
    long offset;
    void* destructor;
} DestroyMemberIfAction;

typedef struct DestroyMemberArrayAction {
    ActionType kind;
    unsigned char flags;
    short object;
    long offset;
    long count;
    long size;
    void* destructor;
} DestroyMemberArrayAction;

typedef struct DeleteAction {
    ActionType kind;
    unsigned char flags;
    short object;
    void* function;
} DeleteAction;

typedef struct DeleteIfAction {
    ActionType kind;
    unsigned char flags;
    short condition;
    short object;
    void* function;
} DeleteIfAction;

typedef struct CatchAction {
    ActionType kind;
    unsigned char unused;
    char* type;
    unsigned short code; // From the start of the function
    short info;
} CatchAction;

typedef struct InCatchAction {
    ActionType kind;
    unsigned char unused;
    short info;
} InCatchAction;

typedef struct SpecificationAction {
    ActionType kind;
    unsigned char unused;
    unsigned short count;
    long code;
    long info;
    char* types[];
} SpecificationAction;

typedef struct CatchLargeAction {
    ActionType kind;
    unsigned char unused;
    char* type;
    long code;
    long info;
} CatchLargeAction;

typedef struct SmallRange {
    unsigned short start;
    unsigned short end;
    unsigned short action;
} SmallRange;

typedef struct SmallTable {
    unsigned short flags;
    SmallRange ranges[0];
} SmallTable;

typedef struct LargeRange {
    unsigned long start;
    unsigned short size; // In instructions
    unsigned short action;
} LargeRange;

typedef struct LargeTable {
    unsigned short flags;
    unsigned short flags2;
    LargeRange ranges[];
} LargeTable;

#define GET_SAVED_GPRS(flags) ((flags) >> 11)
#define GET_SAVED_FPRS(flags) (((flags) >> 6) & 31)
#define HAS_FRAME_POINTER(flags) (((flags) >> 4) & 1)
#define IS_LARGE(flags) (((flags) >> 3) & 1)
#define HAS_PAIRED_SINGLES(flags) (((flags) >> 1) & 1)

typedef struct TableIndex {
    unsigned long function;
    unsigned long size; // The highest bit says that the table is in the index itself
    unsigned long table;
} TableIndex;

#define IS_TABLE_IN_INDEX(size) ((size) >> 31)
#define GET_FUNCTION_SIZE(size) ((size) & 0x7FFFFFFF)

typedef union Paired {
    double d;
    float f[2];
} Paired;

typedef struct FloatRegister {
    double d;
    Paired paired;
} FloatRegister;

typedef struct ThrowContext {
    FloatRegister fpr[32];
    long gpr[32];
    long cr;
    char* stack;
    char* frame; // The local variables
    char* throwStack;
    char* returnAddress;
    char* type;
    void* object;
    void* destructor;
    CatchInfo* catchInfo; // When a `catch` throws its exception again
} ThrowContext;

typedef struct FunctionInfo {
    SmallTable* table;
    char* function;
    char* action;
    char* code;
    char* data;
    char* toc;
} FunctionInfo;

typedef struct Fragment {
    TableIndex* indexStart;
    TableIndex* indexEnd;
    char* codeStart;
    char* codeEnd;
    char* dataStart;
    char* dataEnd;
    char* toc;
    int isUsed;
} Fragment;

// A program, or a module that it loaded
typedef struct Module {
    __eti_init_info* info;
    char* toc;
    int isUsed;
} Module;

typedef struct ActionIterator {
    FunctionInfo info;
    char* stack;
    char* frame;
    long r31;
} ActionIterator;

#define MAX_MODULES 32
#define RETURN_ADDRESS 4

static Module sModules[MAX_MODULES];

typedef void (*DeleteFunc)(void*);

#define GET_KIND(action) (((BranchAction*)(action))->kind)
#define GET_LOCAL(context, type, offset) (*(type*)((context)->frame + (offset)))

// The local variables are after r31 when the function changes the stack
#define GET_FRAME(table, r31, stack) ((HAS_FRAME_POINTER((table)->flags)) ? (char*)(r31) : (stack))

#pragma schedule once

int __register_fragment(struct __eti_init_info* info, char* TOC) {
    Module* module = sModules;
    int i;
    for (i = 0; i < MAX_MODULES; i++, module++) {
        if (module->isUsed == 0) {
            module->info = info;
            module->toc = TOC;
            module->isUsed = 1;
            return i;
        }
    }
    return -1;
}

#pragma schedule twice

void __unregister_fragment(int fragmentID) {
    Module* module;
    if (fragmentID >= 0 && fragmentID < MAX_MODULES) {
        module = &sModules[fragmentID];
        module->info = 0;
        module->toc = 0;
        module->isUsed = 0;
    }
}

static int FindFragment(char* address, Fragment* fragment) {
    Module* module;
    int i;
    __eti_init_info* info;
    for (i = 0, module = sModules; i < MAX_MODULES; ++i, ++module) {
        if (module->isUsed) {
            info = module->info;
            while (1) {
                if (info->code_size == 0) {
                    break;
                }
                if (address >= info->code_start && address < (char*)info->code_start + info->code_size) {
                    fragment->indexStart = (TableIndex*)info->eti_start;
                    fragment->indexEnd = (TableIndex*)info->eti_end;
                    fragment->codeStart = 0;
                    fragment->codeEnd = 0;
                    fragment->dataStart = 0;
                    fragment->dataEnd = 0;
                    fragment->toc = module->toc;
                    fragment->isUsed = module->isUsed;
                    return 1;
                }
                info++;
            }
        }
    }
    return 0;
}

// Finds the table of the function, and the actions for the address
static void FindTable(char* address, FunctionInfo* info) {
    Fragment* fragment;
    Fragment found;
    TableIndex *index, *entry;
    unsigned long offset;
    long first, middle, last;

    info->table = 0;
    info->action = 0;
    if ((FindFragment(address, &found)) == 0) {
        return;
    }
    fragment = &found;
    info->code = fragment->codeStart;
    info->data = fragment->dataStart;
    info->toc = fragment->toc;
    offset = address - fragment->codeStart;

    index = fragment->indexStart;
    for (first = 0, last = fragment->indexEnd - fragment->indexStart;;) {
        if (first > last) {
            return;
        }
        entry = &index[middle = (first + last) / 2];
        if (offset < entry->function) {
            last = middle - 1;
        } else if (offset > entry->function + GET_FUNCTION_SIZE(entry->size)) {
            first = middle + 1;
        } else {
            break;
        }
    }

    info->function = fragment->codeStart + entry->function;
    info->table = IS_TABLE_IN_INDEX(entry->size) ? (SmallTable*)(&entry->table)
                                                 : (SmallTable*)(fragment->dataStart + entry->table);
    offset -= entry->function;
    if (IS_LARGE(info->table->flags)) {
        LargeTable* table = (LargeTable*)info->table;
        LargeRange* range;
        for (range = table->ranges; range->start != 0; range++) {
            unsigned long end = range->start + (range->size * 4);
            if (range->start <= offset && end >= offset) {
                info->action = (char*)table + range->action;
                break;
            }
        }
    } else {
        SmallTable* table = (SmallTable*)info->table;
        SmallRange* range;
        for (range = table->ranges; range->start != 0; range++) {
            if (range->start <= offset && range->end >= offset) {
                info->action = (char*)table + range->action;
                break;
            }
        }
    }
}

static long GetSavedR31(char* stack, FunctionInfo* info) {
    double* fprs;
    long* gprs;
    int gprCount, fprCount;
    fprCount = GET_SAVED_FPRS(info->table->flags);
    fprs = (double*)(stack - fprCount * 8);
    gprCount = GET_SAVED_GPRS(info->table->flags);
    gprs = (long*)fprs;
    return gprs[-1];
}

static ActionType GetAction(const ActionIterator* iterator) {
    if (iterator->info.action == 0) {
        return ACTION_END;
    }
    return GET_KIND(iterator->info.action) & ACTION_TYPE;
}

// After the last action of a function goes to the function that called it
static ActionType GoToNextAction(ActionIterator* iterator) {
    ActionType type;
    for (;;) {
        if (iterator->info.action == 0 || ((type = GET_KIND(iterator->info.action)) & ACTION_LAST) != 0) {
            char *address, *stack;
            stack = *(char**)iterator->stack;
            if (GET_SAVED_GPRS(iterator->info.table->flags)) {
                iterator->r31 = GetSavedR31(stack, &iterator->info);
            }
            address = *(char**)(stack + RETURN_ADDRESS);
            FindTable(address, &iterator->info);
            if (iterator->info.table == 0) {
                std::terminate();
            }
            iterator->stack = stack;
            iterator->frame = GET_FRAME(iterator->info.table, iterator->r31, iterator->stack);
            if (iterator->info.action == 0) {
                continue;
            }
        } else {
            switch (type) {
            case ACTION_DESTROY_LOCAL:
                iterator->info.action += sizeof(DestroyLocalAction);
                break;
            case ACTION_DESTROY_LOCAL_IF:
                iterator->info.action += sizeof(DestroyLocalIfAction);
                break;
            case ACTION_DESTROY_LOCAL_POINTER:
                iterator->info.action += sizeof(DestroyLocalPointerAction);
                break;
            case ACTION_DESTROY_LOCAL_ARRAY:
                iterator->info.action += sizeof(DestroyLocalArrayAction);
                break;
            case ACTION_DESTROY_BASE:
            case ACTION_DESTROY_MEMBER:
                iterator->info.action += sizeof(DestroyMemberAction);
                break;
            case ACTION_DESTROY_MEMBER_IF:
                iterator->info.action += sizeof(DestroyMemberIfAction);
                break;
            case ACTION_DESTROY_MEMBER_ARRAY:
                iterator->info.action += sizeof(DestroyMemberArrayAction);
                break;
            case ACTION_DELETE:
                iterator->info.action += sizeof(DeleteAction);
                break;
            case ACTION_DELETE_IF:
                iterator->info.action += sizeof(DeleteIfAction);
                break;
            case ACTION_CATCH:
                iterator->info.action += sizeof(CatchAction);
                break;
            case ACTION_CATCH_LARGE:
                iterator->info.action += sizeof(CatchLargeAction);
                break;
            case ACTION_IN_CATCH:
                iterator->info.action += sizeof(InCatchAction);
                break;
            case ACTION_SPECIFICATION:
                iterator->info.action += sizeof(SpecificationAction) +
                                         ((SpecificationAction*)iterator->info.action)->count * sizeof(void*);
                break;
            default:
                std::terminate();
            }
        }
        type = GET_KIND(iterator->info.action) & ACTION_TYPE;
        if (type == ACTION_BRANCH) {
            iterator->info.action = ((char*)iterator->info.table) + ((BranchAction*)iterator->info.action)->target;
            type = GET_KIND(iterator->info.action) & ACTION_TYPE;
        }
        return type;
    }
}

// Takes from the stack the registers that the function saved. Gives the return address.
static char* PopFunction(ThrowContext* context, FunctionInfo* info) {
    char *stack, *nextStack;
    double* fprs;
    long* gprs;
    int gprCount, fprCount;
    FloatRegister* paired;
    int i, j;
    stack = context->stack;
    nextStack = *(char**)stack;

    fprCount = GET_SAVED_FPRS(info->table->flags);
    if (HAS_PAIRED_SINGLES(info->table->flags)) {
        paired = (FloatRegister*)(nextStack - fprCount * 16);
        fprs = (double*)paired;
    } else {
        fprs = (double*)(nextStack - fprCount * 8);
    }
    if (HAS_PAIRED_SINGLES(info->table->flags)) {
        for (i = 32 - fprCount, j = 0; i < 32; ++i, ++j) {
            context->fpr[i].paired.f[0] = paired[j].paired.f[0];
            context->fpr[i].paired.f[1] = paired[j].paired.f[1];
            context->fpr[i].d = paired[j].d;
        }
    } else {
        for (i = 32 - fprCount, j = 0; i < 32; ++i, ++j) {
            context->fpr[i].d = fprs[j];
        }
    }

    gprCount = GET_SAVED_GPRS(info->table->flags);
    gprs = (long*)fprs;
    gprs -= gprCount;
    for (i = 32 - gprCount, j = 0; i < 32; ++i, ++j) {
        context->gpr[i] = gprs[j];
    }
    context->stack = nextStack;
    return *(char**)(nextStack + RETURN_ADDRESS);
}

static void DestroyLocal(ThrowContext* context, const DestroyLocalAction* action) {
    DESTROY(action->destructor, context->frame + action->object);
}

static void DestroyLocalIf(ThrowContext* context, const DestroyLocalIfAction* action) {
    int condition = FIRST_IN_REGISTER(action->flags) ? (char)context->gpr[action->condition]
                                                     : GET_LOCAL(context, char, action->condition);
    if (condition) {
        DESTROY(action->destructor, context->frame + action->object);
    }
}

static void DestroyLocalPointer(ThrowContext* context, const DestroyLocalPointerAction* action) {
    void* object = FIRST_IN_REGISTER(action->flags) ? (void*)context->gpr[action->pointer]
                                                    : GET_LOCAL(context, void*, action->pointer);
    DESTROY(action->destructor, object);
}

static void DestroyLocalArray(ThrowContext* context, const DestroyLocalArrayAction* action) {
    char* object = context->frame + action->array;
    long count = action->count;
    long size = action->size;
    for (object = object + size * count; count > 0; count--) {
        object -= size;
        DESTROY(action->destructor, object);
    }
}

static void DestroyMember(ThrowContext* context, const DestroyMemberAction* action) {
    char* object = FIRST_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                    : GET_LOCAL(context, char*, action->object);
    DESTROY(action->destructor, object + action->offset);
}

static void DestroyBase(ThrowContext* context, const DestroyMemberAction* action) {
    char* object = FIRST_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                    : GET_LOCAL(context, char*, action->object);
    DESTROY_BASE(action->destructor, object + action->offset);
}

static void DestroyMemberIf(ThrowContext* context, const DestroyMemberIfAction* action) {
    char* object = SECOND_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                     : GET_LOCAL(context, char*, action->object);
    int condition = FIRST_IN_REGISTER(action->flags) ? (short)context->gpr[action->condition]
                                                     : GET_LOCAL(context, short, action->condition);
    if (condition) {
        DESTROY_BASE(action->destructor, object + action->offset);
    }
}

static void DestroyMemberArray(ThrowContext* context, const DestroyMemberArrayAction* action) {
    char* object = FIRST_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                    : GET_LOCAL(context, char*, action->object);
    long count = action->count;
    long size = action->size;
    object += action->offset;
    for (object = object + size * count; count > 0; count--) {
        object -= size;
        DESTROY(action->destructor, object);
    }
}

static void Delete(ThrowContext* context, const DeleteAction* action) {
    char* object = FIRST_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                    : GET_LOCAL(context, char*, action->object);
    ((DeleteFunc)action->function)(object);
}

static void DeleteIf(ThrowContext* context, const DeleteIfAction* action) {
    char* object = SECOND_IN_REGISTER(action->flags) ? (char*)context->gpr[action->object]
                                                     : GET_LOCAL(context, char*, action->object);
    int condition = FIRST_IN_REGISTER(action->flags) ? (char)context->gpr[action->condition]
                                                     : GET_LOCAL(context, char, action->condition);
    if (condition) {
        ((DeleteFunc)action->function)(object);
    }
}

// Does the actions of all the functions until the one of the action `last`
static void Unwind(ThrowContext* context, FunctionInfo* info, void* last) {
    ActionType type;
#pragma exception_terminate
    for (;;) {
        if (info->action == 0) {
            char* address;
            address = PopFunction(context, info);
            FindTable(address, info);
            if (info->table == 0) {
                std::terminate();
            }
            context->frame = GET_FRAME(info->table, context->gpr[31], context->stack);
            continue;
        }

        type = GET_KIND(info->action);
        switch (type & ACTION_TYPE) {
        case ACTION_BRANCH:
            info->action = ((char*)info->table) + ((BranchAction*)info->action)->target;
            break;
        case ACTION_DESTROY_LOCAL:
            DestroyLocal(context, (DestroyLocalAction*)info->action);
            info->action += sizeof(DestroyLocalAction);
            break;
        case ACTION_DESTROY_LOCAL_IF:
            DestroyLocalIf(context, (DestroyLocalIfAction*)info->action);
            info->action += sizeof(DestroyLocalIfAction);
            break;
        case ACTION_DESTROY_LOCAL_POINTER:
            DestroyLocalPointer(context, (DestroyLocalPointerAction*)info->action);
            info->action += sizeof(DestroyLocalPointerAction);
            break;
        case ACTION_DESTROY_LOCAL_ARRAY:
            DestroyLocalArray(context, (DestroyLocalArrayAction*)info->action);
            info->action += sizeof(DestroyLocalArrayAction);
            break;
        case ACTION_DESTROY_BASE:
            DestroyBase(context, (DestroyMemberAction*)info->action);
            info->action += sizeof(DestroyMemberAction);
            break;
        case ACTION_DESTROY_MEMBER:
            DestroyMember(context, (DestroyMemberAction*)info->action);
            info->action += sizeof(DestroyMemberAction);
            break;
        case ACTION_DESTROY_MEMBER_IF:
            DestroyMemberIf(context, (DestroyMemberIfAction*)info->action);
            info->action += sizeof(DestroyMemberIfAction);
            break;
        case ACTION_DESTROY_MEMBER_ARRAY:
            DestroyMemberArray(context, (DestroyMemberArrayAction*)info->action);
            info->action += sizeof(DestroyMemberArrayAction);
            break;
        case ACTION_DELETE:
            Delete(context, (DeleteAction*)info->action);
            info->action += sizeof(DeleteAction);
            break;
        case ACTION_DELETE_IF:
            DeleteIf(context, (DeleteIfAction*)info->action);
            info->action += sizeof(DeleteIfAction);
            break;
        case ACTION_CATCH:
            if (last == (void*)info->action) {
                return;
            }
            info->action += sizeof(CatchAction);
            break;
        case ACTION_CATCH_LARGE:
            if (last == (void*)info->action) {
                return;
            }
            info->action += sizeof(CatchLargeAction);
            break;
        case ACTION_IN_CATCH: {
            CatchInfo* catchInfo;
            catchInfo = (CatchInfo*)(context->frame + ((InCatchAction*)info->action)->info);
            if (catchInfo->destructor) {
                if (context->object == catchInfo->object) {
                    context->destructor = catchInfo->destructor;
                } else {
                    DESTROY(catchInfo->destructor, catchInfo->object);
                }
            }
            info->action += sizeof(InCatchAction);
        } break;
        case ACTION_SPECIFICATION:
            if (last == (void*)info->action) {
                return;
            }
            info->action +=
                sizeof(SpecificationAction) + ((SpecificationAction*)info->action)->count * sizeof(void*);
            break;
        default:
            std::terminate();
        }
        if (type & ACTION_LAST) {
            info->action = 0;
        }
    }
}

static int IsInSpecification(char* type, SpecificationAction* specification) {
    long i, offset;
    for (i = 0; i < specification->count; i++) {
        if (__throw_catch_compare(type, specification->types[i], &offset)) {
            return 1;
        }
    }
    return 0;
}

// The function threw a type that is not in its `throw (...)`
extern void __unexpected(CatchInfo* info) {
    SpecificationAction* specification = (SpecificationAction*)info->stackTop;
#pragma exception_magic
    try {
        std::unexpected();
    } catch (...) {
        if (IsInSpecification((char*)((CatchInfo*)&__exception_magic)->type, specification)) {
            throw;
        }
        if (IsInSpecification("!bad_exception!!", specification)) {
            throw std::bad_exception();
        }
        if (IsInSpecification("!std::bad_exception!!", specification)) {
            throw std::bad_exception();
        }
    }
    std::terminate();
}

static asm void GoTo(register ThrowContext* context, register void* toc, register void* address) {
    nofralloc
    mr r8, address
    mr r2, toc
    lwz r0, context->cr
    mtcrf 255, r0
    lmw r13, context->gpr[13]
    la r7, context->fpr[14].paired
    psq_lx f14, 0, r7, 0, 0
    lfd f14, context->fpr[14].d
    la r7, context->fpr[15].paired
    psq_lx f15, 0, r7, 0, 0
    lfd f15, context->fpr[15].d
    la r7, context->fpr[16].paired
    psq_lx f16, 0, r7, 0, 0
    lfd f16, context->fpr[16].d
    la r7, context->fpr[17].paired
    psq_lx f17, 0, r7, 0, 0
    lfd f17, context->fpr[17].d
    la r7, context->fpr[18].paired
    psq_lx f18, 0, r7, 0, 0
    lfd f18, context->fpr[18].d
    la r7, context->fpr[19].paired
    psq_lx f19, 0, r7, 0, 0
    lfd f19, context->fpr[19].d
    la r7, context->fpr[20].paired
    psq_lx f20, 0, r7, 0, 0
    lfd f20, context->fpr[20].d
    la r7, context->fpr[21].paired
    psq_lx f21, 0, r7, 0, 0
    lfd f21, context->fpr[21].d
    la r7, context->fpr[22].paired
    psq_lx f22, 0, r7, 0, 0
    lfd f22, context->fpr[22].d
    la r7, context->fpr[23].paired
    psq_lx f23, 0, r7, 0, 0
    lfd f23, context->fpr[23].d
    la r7, context->fpr[24].paired
    psq_lx f24, 0, r7, 0, 0
    lfd f24, context->fpr[24].d
    la r7, context->fpr[25].paired
    psq_lx f25, 0, r7, 0, 0
    lfd f25, context->fpr[25].d
    la r7, context->fpr[26].paired
    psq_lx f26, 0, r7, 0, 0
    lfd f26, context->fpr[26].d
    la r7, context->fpr[27].paired
    psq_lx f27, 0, r7, 0, 0
    lfd f27, context->fpr[27].d
    la r7, context->fpr[28].paired
    psq_lx f28, 0, r7, 0, 0
    lfd f28, context->fpr[28].d
    la r7, context->fpr[29].paired
    psq_lx f29, 0, r7, 0, 0
    lfd f29, context->fpr[29].d
    la r7, context->fpr[30].paired
    psq_lx f30, 0, r7, 0, 0
    lfd f30, context->fpr[30].d
    la r7, context->fpr[31].paired
    psq_lx f31, 0, r7, 0, 0
    lfd f31, context->fpr[31].d
    mtlr r8
    lwz r1, context->throwStack
    lwz r3, context->stack
    lwz r3, 0(r3)
    stw r3, 0(r1)
    blr
}

static void GoToUnexpected(ThrowContext* context, FunctionInfo* info, SpecificationAction* specification) {
    CatchInfo* catchInfo;
#pragma exception_terminate
    Unwind(context, info, specification);
    catchInfo = (CatchInfo*)(context->frame + specification->info);
    catchInfo->object = context->object;
    catchInfo->type = context->type;
    catchInfo->destructor = context->destructor;
    catchInfo->stackTop = specification;
    GoTo(context, info->toc, info->function + specification->code);
}

static void Throw(ThrowContext* context) {
    ActionIterator iterator;
    FunctionInfo info;
    ActionType type;
    CatchInfo* catchInfo;
    long offset;

    FindTable(context->returnAddress, &info);
    if (info.table == 0) {
        std::terminate();
    }
    context->frame = GET_FRAME(info.table, context->gpr[31], context->stack);

    if (context->type == 0) { // `throw;` in a `catch`: finds the exception of it
        iterator.info = info;
        iterator.stack = context->stack;
        iterator.frame = context->frame;
        iterator.r31 = context->gpr[31];
        for (type = GetAction(&iterator);; type = GoToNextAction(&iterator)) {
            switch (type) {
            case ACTION_IN_CATCH:
                break;
            case ACTION_END:
            case ACTION_DESTROY_LOCAL:
            case ACTION_DESTROY_LOCAL_IF:
            case ACTION_DESTROY_LOCAL_POINTER:
            case ACTION_DESTROY_LOCAL_ARRAY:
            case ACTION_DESTROY_BASE:
            case ACTION_DESTROY_MEMBER:
            case ACTION_DESTROY_MEMBER_IF:
            case ACTION_DESTROY_MEMBER_ARRAY:
            case ACTION_DELETE:
            case ACTION_DELETE_IF:
            case ACTION_CATCH:
            case ACTION_CATCH_LARGE:
            case ACTION_SPECIFICATION:
                continue;
            case ACTION_TERMINATE:
            default:
                std::terminate();
            }
            break;
        }
        catchInfo = (CatchInfo*)(iterator.frame + ((InCatchAction*)iterator.info.action)->info);
        context->type = (char*)catchInfo->type;
        context->object = catchInfo->object;
        context->destructor = 0;
        context->catchInfo = catchInfo;
    } else {
        context->catchInfo = 0L;
    }

    iterator.info = info;
    iterator.stack = context->stack;
    iterator.frame = context->frame;
    iterator.r31 = context->gpr[31];
    for (type = GetAction(&iterator);; type = GoToNextAction(&iterator)) {
        switch (type) {
        case ACTION_CATCH_LARGE:
            if (__throw_catch_compare(context->type, ((CatchLargeAction*)iterator.info.action)->type, &offset)) {
                break;
            }
            continue;
        case ACTION_CATCH:
            if (__throw_catch_compare(context->type, ((CatchAction*)iterator.info.action)->type, &offset)) {
                break;
            }
            continue;
        case ACTION_SPECIFICATION:
            if (!IsInSpecification(context->type, (SpecificationAction*)iterator.info.action)) {
                GoToUnexpected(context, &info, (SpecificationAction*)iterator.info.action);
            }
            continue;
        case ACTION_END:
        case ACTION_DESTROY_LOCAL:
        case ACTION_DESTROY_LOCAL_IF:
        case ACTION_DESTROY_LOCAL_POINTER:
        case ACTION_DESTROY_LOCAL_ARRAY:
        case ACTION_DESTROY_BASE:
        case ACTION_DESTROY_MEMBER:
        case ACTION_DESTROY_MEMBER_IF:
        case ACTION_DESTROY_MEMBER_ARRAY:
        case ACTION_DELETE:
        case ACTION_DELETE_IF:
        case ACTION_IN_CATCH:
            continue;
        case ACTION_TERMINATE:
        default:
            std::terminate();
        }
        break;
    }

    if (type == ACTION_CATCH_LARGE) {
        CatchLargeAction* action;
        action = (CatchLargeAction*)iterator.info.action;
        Unwind(context, &info, action);
        catchInfo = (CatchInfo*)(context->frame + action->info);
        catchInfo->object = context->object;
        catchInfo->type = context->type;
        catchInfo->destructor = context->destructor;
        if (*context->type == '*') {
            catchInfo->subobject = &catchInfo->pointerCopy;
            catchInfo->pointerCopy = *(long*)context->object + offset;
        } else {
            catchInfo->subobject = (char*)context->object + offset;
        }
        GoTo(context, info.toc, info.function + action->code);
    } else {
        CatchAction* action;
        action = (CatchAction*)iterator.info.action;
        Unwind(context, &info, action);
        catchInfo = (CatchInfo*)(context->frame + action->info);
        catchInfo->object = context->object;
        catchInfo->type = context->type;
        catchInfo->destructor = context->destructor;
        if (*context->type == '*') {
            catchInfo->subobject = &catchInfo->pointerCopy;
            catchInfo->pointerCopy = *(long*)context->object + offset;
        } else {
            catchInfo->subobject = (char*)context->object + offset;
        }
        GoTo(context, info.toc, info.function + action->code);
    }
}

asm void __throw(char* type, void* object, void* destructor) {
    ThrowContext context;
    fralloc
    stmw r13, context.gpr[13]
    stfd f14, context.fpr[14].d
    la r3, context.fpr[14].paired
    psq_stx f14, 0, r3, 0, 0
    stfd f15, context.fpr[15].d
    la r3, context.fpr[15].paired
    psq_stx f15, 0, r3, 0, 0
    stfd f16, context.fpr[16].d
    la r3, context.fpr[16].paired
    psq_stx f16, 0, r3, 0, 0
    stfd f17, context.fpr[17].d
    la r3, context.fpr[17].paired
    psq_stx f17, 0, r3, 0, 0
    stfd f18, context.fpr[18].d
    la r3, context.fpr[18].paired
    psq_stx f18, 0, r3, 0, 0
    stfd f19, context.fpr[19].d
    la r3, context.fpr[19].paired
    psq_stx f19, 0, r3, 0, 0
    stfd f20, context.fpr[20].d
    la r3, context.fpr[20].paired
    psq_stx f20, 0, r3, 0, 0
    stfd f21, context.fpr[21].d
    la r3, context.fpr[21].paired
    psq_stx f21, 0, r3, 0, 0
    stfd f22, context.fpr[22].d
    la r3, context.fpr[22].paired
    psq_stx f22, 0, r3, 0, 0
    stfd f23, context.fpr[23].d
    la r3, context.fpr[23].paired
    psq_stx f23, 0, r3, 0, 0
    stfd f24, context.fpr[24].d
    la r3, context.fpr[24].paired
    psq_stx f24, 0, r3, 0, 0
    stfd f25, context.fpr[25].d
    la r3, context.fpr[25].paired
    psq_stx f25, 0, r3, 0, 0
    stfd f26, context.fpr[26].d
    la r3, context.fpr[26].paired
    psq_stx f26, 0, r3, 0, 0
    stfd f27, context.fpr[27].d
    la r3, context.fpr[27].paired
    psq_stx f27, 0, r3, 0, 0
    stfd f28, context.fpr[28].d
    la r3, context.fpr[28].paired
    psq_stx f28, 0, r3, 0, 0
    stfd f29, context.fpr[29].d
    la r3, context.fpr[29].paired
    psq_stx f29, 0, r3, 0, 0
    stfd f30, context.fpr[30].d
    la r3, context.fpr[30].paired
    psq_stx f30, 0, r3, 0, 0
    stfd f31, context.fpr[31].d
    la r3, context.fpr[31].paired
    psq_stx f31, 0, r3, 0, 0
    mfcr r3
    stw r3, context.cr
    lwz r3, 0(r1)
    lwz r4, RETURN_ADDRESS(r3)
    stw r3, context.stack
    stw r3, context.throwStack
    stw r4, context.returnAddress
    lwz r3, type
    stw r3, context.type
    lwz r3, object
    stw r3, context.object
    lwz r3, destructor
    stw r3, context.destructor
    la r3, context
    bl Throw
    nop
    frfree
    blr
}

void __end__catch(CatchInfo* info) {
    if (info->object && info->destructor) {
        DESTROY(info->destructor, info->object);
    }
}
