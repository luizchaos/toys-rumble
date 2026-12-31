#ifndef GAME_WORLD_CKDTREE_H
#define GAME_WORLD_CKDTREE_H

#include <algorithm>
#include <math.h>
#include <memory>

#include "game/world/BKDTreeLink.h"
#include "nw4r/math.h"

// Divides a space in two, by the coordinate `Axis`: 0 for x and 2 for z. The children use the other one.
template <int Axis, int Depth> class KDTreeZXNode : public IKDTreeLinkRemoved {
public:
    typedef KDTreeZXNode<(Axis == 2 ? 0 : 2), Depth> Other;

    explicit KDTreeZXNode(Other* parent) : parent_(parent) {}
    ~KDTreeZXNode() {
        while (objects_.GetNext() != &objects_) {
            objects_.GetPrevious()->Detach();
        }
    }
    virtual void OnLinkRemoved(); // Deletes the node when it is empty

    void RemoveChild(Other* child);
    bool HasNoObjects() const { return objects_.GetNext() == &objects_; }

    Other* parent_;
    std::tr1::shared_ptr<Other> children_[2];
    BKDTreeLink objects_; // The ones that are in both sides
};

template <int Axis, int Depth> void KDTreeZXNode<Axis, Depth>::OnLinkRemoved() {
    if (HasNoObjects() && !children_[0] && !children_[1] && parent_ != NULL) {
        parent_->RemoveChild(this);
    }
}

template <int Axis, int Depth> void KDTreeZXNode<Axis, Depth>::RemoveChild(Other* child) {
    if (child == children_[0].get()) {
        if (HasNoObjects() && !children_[1] && parent_ != NULL) {
            parent_->RemoveChild(this);
        } else {
            children_[0].reset();
        }
    } else {
        if (HasNoObjects() && !children_[0] && parent_ != NULL) {
            parent_->RemoveChild(this);
        } else {
            children_[1].reset();
        }
    }
}

// The position of the highest bit
template <int Bits> struct CHighestBit {
    static int Get(int value) {
        enum { HALF = Bits / 2 };
        if (value < (1 << HALF)) {
            return CHighestBit<HALF>::Get(value);
        }
        return HALF + CHighestBit<Bits - HALF>::Get(value >> HALF);
    }
};
template <> struct CHighestBit<1> {
    static int Get(int value) { return 0; }
};

// The objects of a world by place. The world is a square of cells, without the height. An object is in the smallest
// node that has it whole. T has GetBounds and is a BKDTreeLink.
template <typename T> class CKDTree {
public:
    enum {
        DEPTH = 9,
        CELL_COUNT = 1 << DEPTH,
    };
    typedef KDTreeZXNode<0, DEPTH> NodeX;
    typedef KDTreeZXNode<2, DEPTH> NodeZ;

    void Insert(T* object) {
        if (!root_.node) {
            return;
        }
        const nw4r::math::AABB& bounds = object->GetBounds();
        int zMin;
        int zMax;
        int xMin;
        int xMax;
        GetCells(bounds.min.z, bounds.max.z, origin_.z, scale_.z, zMin, zMax);
        GetCells(bounds.min.x, bounds.max.x, origin_.x, scale_.x, xMin, xMax);
        // The level of the first division that crosses the object
        int zBits = GetBitCount(zMin ^ zMax);
        int xBits = GetBitCount(xMin ^ xMax);
        int zLevel = DEPTH - zBits;
        int xLevel = DEPTH - xBits;

        NodeZ* node = root_.node.get();
        int mask = CELL_COUNT;
        for (int level = 0;; level++) {
            mask >>= 1;
            if (level == zLevel) {
                static_cast<BKDTreeLink*>(object)->LinkTo(&node->objects_, node);
                return;
            }
            std::tr1::shared_ptr<NodeX>& child = node->children_[(zMin & mask) != 0];
            if (child.get() == NULL) {
                child.reset(new NodeX(node));
            }
            NodeX* nodeX = child.get();
            if (xLevel == level) {
                static_cast<BKDTreeLink*>(object)->LinkTo(&nodeX->objects_, nodeX);
                return;
            }
            std::tr1::shared_ptr<NodeZ>& grandchild = nodeX->children_[(xMin & mask) != 0];
            if (grandchild.get() == NULL) {
                grandchild.reset(new NodeZ(nodeX));
            }
            node = grandchild.get();
        }
    }

private:
    struct Root {
        std::tr1::shared_ptr<NodeZ> node;
    };

    static void GetCells(const float& min, const float& max, const float& origin, const float& scale, int& first,
                         int& last) {
        first = GetCell(scale, min, origin);
        last = GetCell(scale, max, origin);
    }
    static int GetCell(float scale, float value, float origin) {
        int high;
        int low;
        int cell = static_cast<int>(static_cast<float>(floor(scale * (value - origin))));
        high = CELL_COUNT - 1;
        low = 0;
        return std::min(std::max(low, cell), high);
    }
    static int GetBitCount(int value) { return (value <= 0 ? -1 : CHighestBit<DEPTH>::Get(value)) + 1; }

    Root root_;
    nw4r::math::AABB bounds_;
    nw4r::math::VEC3 origin_;
    nw4r::math::VEC3 scale_; // From a position to a cell
};

#endif
