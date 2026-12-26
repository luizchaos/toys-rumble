#ifndef GAME_WORLD_CBSPTREE_H
#define GAME_WORLD_CBSPTREE_H

#include "nw4r/math.h"
#include "types.h"

// Finds the first polygon that a line touches. Each node of the tree divides the space with a plane.
class CBSPTree {
public:
    struct Node {
        nw4r::math::VEC3 normal;
        float distance;
        union {
            u16 children[4]; // Behind the plane, on it in both directions, and in front of it
            struct {
                u32 mark;
                u32 dataOffset;
            } leaf;
        };

        float GetDistance(const nw4r::math::VEC3& point) const { return distance + normal.Dot(point); }
    };

    struct Line {
        nw4r::math::VEC3 start;
        nw4r::math::VEC3 direction;
    };

    struct Trace : Line {
        // The result: a point at `start` + `direction` * `position`
        float position;
        const Node* node;
        const void* data; // What the file has about the polygon
    };

    CBSPTree();
    ~CBSPTree();

    void SetFile(const void* file);

    // Between two positions of the line
    bool FindHit(Trace& trace, float first, float last) const;

private:
    bool FindHit(const Node* node, Trace& trace, float first, float last) const;

    const Node* GetChild(const Node* node, int index) const {
        const Node* nodes = static_cast<const Node*>(file_);
        const u16 child = node->children[index];
        if (child == 0) {
            return NULL;
        }
        if (child == 0xFFFF) {
            return NULL;
        }
        return nodes + child;
    }

    const void* file_;
};

#endif
