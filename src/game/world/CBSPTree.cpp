#include "game/world/CBSPTree.h"
#include <math.h>

#define LEAF_MARK 0xFFFFFFFF
#define ROOT_INDEX 2 // After the header of the file

// The children of a node
#define CHILD_BEHIND 0
#define CHILD_ON_PLANE_FORWARD 1
#define CHILD_ON_PLANE_BACKWARD 2
#define CHILD_IN_FRONT 3

static const float TOLERANCE = 0.001f;

CBSPTree::CBSPTree() : file_(NULL) {}

CBSPTree::~CBSPTree() {}

void CBSPTree::SetFile(const void* file) {
    file_ = file;
}

bool CBSPTree::FindHit(Trace& trace, float first, float last) const {
    return FindHit(static_cast<const Node*>(file_) + ROOT_INDEX, trace, first, last);
}

bool CBSPTree::FindHit(const Node* node, Trace& trace, float first, float last) const {
    if (node == NULL) {
        return false;
    }

    const float speed = nw4r::math::VEC3Dot(&node->normal, &trace.direction);
    if (node->leaf.mark == LEAF_MARK) {
        if (0.0f <= speed) {
            return false; // The line comes from behind the polygon
        }
        const float position = (-node->distance - nw4r::math::VEC3Dot(&node->normal, &trace.start)) / speed;
        const bool isHit = first - TOLERANCE <= position && position <= last + TOLERANCE;
        if (isHit) {
            trace.position = position;
            trace.node = node;
            trace.data = static_cast<const u8*>(file_) + node->leaf.dataOffset;
        }
        return isHit;
    }

    const float distance = -node->distance - nw4r::math::VEC3Dot(&node->normal, &trace.start);
    int side = distance < 0.0f ? CHILD_BEHIND : CHILD_IN_FRONT;
    if (distance == 0.0f) {
        side = 0.0f < speed ? CHILD_BEHIND : CHILD_IN_FRONT;
    }

    if (fabsf(speed) <= TOLERANCE) {
        // Parallel to the plane
        if (fabsf(distance) <= TOLERANCE && FindHit(GetChild(node, CHILD_IN_FRONT - side), trace, first, last)) {
            return true;
        }
        return FindHit(GetChild(node, side), trace, first, last);
    }

    const float position = distance / speed;
    if (position <= 0.0f) {
        if (FindHit(GetChild(node, side), trace, first, last)) {
            return true;
        }
    } else if (position < first - TOLERANCE) {
        if (FindHit(GetChild(node, CHILD_IN_FRONT - side), trace, first, last)) {
            return true;
        }
    } else if (position <= last + TOLERANCE) {
        // The line crosses the plane
        if (side == CHILD_BEHIND) {
            if (FindHit(GetChild(node, CHILD_BEHIND), trace, first, position)) {
                return true;
            }
            if (FindHit(GetChild(node, CHILD_ON_PLANE_FORWARD), trace, position, position)) {
                return true;
            }
            if (FindHit(GetChild(node, CHILD_IN_FRONT), trace, position, last)) {
                return true;
            }
        } else {
            if (FindHit(GetChild(node, CHILD_IN_FRONT), trace, first, position)) {
                return true;
            }
            if (FindHit(GetChild(node, CHILD_ON_PLANE_BACKWARD), trace, position, position)) {
                return true;
            }
            if (FindHit(GetChild(node, CHILD_BEHIND), trace, position, last)) {
                return true;
            }
        }
    } else {
        if (FindHit(GetChild(node, side), trace, first, last)) {
            return true;
        }
    }
    return false;
}
