#include "nw4r/g3d_res.h"

#include <string.h>

namespace nw4r {
namespace g3d {

// Each node has the position of a bit of the name, which says the side to go

ResDicNodeData* ResDic::Get(const ResName name) const {
    u32 length = name.GetLength();
    const char* text = name.GetName();
    const ResDicData& dictionary = ref();
    const ResDicNodeData* previous = &dictionary.nodes[0];
    const ResDicNodeData* node = &dictionary.nodes[previous->left];
    while (previous->id > node->id) {
        previous = node;
        u32 position = node->id >> 3;
        u32 bit = node->id & 7;
        if (position < length && (text[position] >> bit) & 1) {
            node = &dictionary.nodes[node->right];
        } else {
            node = &dictionary.nodes[node->left];
        }
    }

    if (name == ResName((char*)(&dictionary) + node->nameOffset - sizeof(u32))) {
        return const_cast<ResDicNodeData*>(node);
    }
    return NULL;
}

ResDicNodeData* ResDic::Get(const char* text, u32 length) const {
    const ResDicData& dictionary = ref();
    const ResDicNodeData* previous = &dictionary.nodes[0];
    const ResDicNodeData* node = &dictionary.nodes[previous->left];
    while (previous->id > node->id) {
        previous = node;
        u32 position = node->id >> 3;
        u32 bit = node->id & 7;
        if (position < length && (text[position] >> bit) & 1) {
            node = &dictionary.nodes[node->right];
        } else {
            node = &dictionary.nodes[node->left];
        }
    }

    if (node->nameOffset != 0 && strcmp(text, GetPointer<char>(node->nameOffset)) == 0) {
        return const_cast<ResDicNodeData*>(node);
    }
    return NULL;
}

void* ResDic::operator[](const char* name) const {
    if (IsValid() && name != NULL) {
        ResDicNodeData* node = Get(name, strlen(name));
        if (node != NULL) {
            return const_cast<void*>(GetRawPointer<void>(node->dataOffset));
        }
    }
    return NULL;
}

void* ResDic::Find(const char* name, u32 length) const {
    if (IsValid()) {
        ResDicNodeData* node = Get(name, length);
        if (node != NULL) {
            return const_cast<void*>(GetRawPointer<void>(node->dataOffset));
        }
    }
    return NULL;
}

void* ResDic::operator[](const ResName name) const {
    if (IsValid() && name.IsValid()) {
        ResDicNodeData* node = Get(name);
        if (node != NULL) {
            return const_cast<void*>(GetRawPointer<void>(node->dataOffset));
        }
    }
    return NULL;
}

s32 ResDic::GetIndex(const ResName name) const {
    if (IsValid() && name.IsValid()) {
        ResDicNodeData* node = Get(name);
        if (node != NULL) {
            return node - (ref().nodes + 1);
        }
    }
    return NOT_FOUND;
}

} // namespace g3d
} // namespace nw4r
