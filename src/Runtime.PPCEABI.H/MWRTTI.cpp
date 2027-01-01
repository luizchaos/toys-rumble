#include <stddef.h>
#include <typeinfo>

typedef struct TypeInfo TypeInfo;

typedef struct BaseInfo {
    TypeInfo* type;
    long offset; // With the bit 31, it is an AmbiguousBase
} BaseInfo;

// A base that the class has more than once. The `count` classes that it can come from are after it.
typedef struct AmbiguousBase {
    TypeInfo* type;
    long offset;
    long count;
} AmbiguousBase;

struct TypeInfo {
    const char* name;
    BaseInfo* bases;
};

// Before the functions of a virtual table
typedef struct VtableHeader {
    TypeInfo* type;
    long offset;
} VtableHeader;

extern "C" {
void* __get_typeid(void* object, long vtableOffset);
void* __dynamic_cast(void* object, int vtableOffset, TypeInfo* type, TypeInfo* staticType, short isReference);
}

static TypeInfo sUnknownType = {"???"};

static int compareNames(const char* a, const char* b) {
    for (; *a == *b; a++, b++) {
        if (*a == 0) {
            return 0;
        }
    }
    return *(unsigned char*)a - *(unsigned char*)b;
}

void* __get_typeid(void* object, long vtableOffset) {
    if (object == NULL) {
        throw std::bad_typeid();
    }
    if ((object = **(void***)((char*)object + vtableOffset)) == 0) {
        return &sUnknownType;
    }
    return object;
}

void* __dynamic_cast(void* object, int vtableOffset, TypeInfo* type, TypeInfo* staticType, short isReference) {
    VtableHeader* header;
    BaseInfo* base;
    void* whole;
    int i;
    int count;
    long offset;
    if (object == NULL) {
        return NULL;
    }
    header = *(VtableHeader**)((char*)object + vtableOffset);
    if (header->type != NULL) {
        whole = (char*)object + header->offset;
        if (type == NULL || compareNames(header->type->name, type->name) == 0) {
            return whole;
        }
        base = header->type->bases;
        if (base != NULL) {
            for (; base->type; base++) {
                if (base->offset & 0x80000000) {
                    offset = base->offset & 0x7FFFFFFF;
                    count = ((AmbiguousBase*)base)->count;
                    if (header->offset + offset == 0 && compareNames(base->type->name, type->name) == 0) {
                        base = (BaseInfo*)((AmbiguousBase*)base + 1);
                        for (i = 0; i < count; i++) {
                            if (header->offset + base->offset == 0 &&
                                compareNames(base->type->name, staticType->name) == 0) {
                                return (char*)whole + base->offset;
                            }
                            base++;
                        }
                        break;
                    } else {
                        base = (BaseInfo*)((AmbiguousBase*)base + 1);
                        base += count - 1;
                    }
                } else if (compareNames(base->type->name, type->name) == 0) {
                    return (char*)whole + base->offset;
                }
            }
        }
    }
    if (isReference) {
        throw std::bad_cast();
    }
    return NULL;
}
