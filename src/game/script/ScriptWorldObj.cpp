// The functions that the scripts use for all the objects of the world
#include <algorithm>
#include <list>
#include <set>
#include <vector>

#include "game/core/Math.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/CEnemyPii.h"
#include "game/toys/CPii.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPlayerPii.h"
#include "game/world/BModelObj.h"
#include "game/world/BWorld.h"
#include "game/world/CBSPTree.h"
#include "game/world/CDividedGround.h"
#include "game/world/CItem.h"
#include "nw4r/math.h"

using nw4r::math::VEC2;
using nw4r::math::VEC3;

typedef std::list<BWorldObj*> ObjectList;

// The functions of this file call each other, and the ones of the headers too
#pragma dont_inline on

static const float WALL_DISTANCE = 0.05f; // The objects do not go nearer to a wall
static const float TRACE_MARGIN = 0.3f;   // Starts a little behind the object

int GetObjectID(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushInt(object ? object->GetID() : 0);
    return 0;
}

int DestroyObject(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        if (object == engine->GetOwner()) {
            engine->PushInt(1);
            return 3; // The script stops
        }
        std::tr1::shared_ptr<BWorldObj> shared = object->shared_from_this();
        BWorld* world = shared->GetWorld();
        world->Remove(shared);
        engine->PushInt(1);
        return 0;
    }
    engine->PushInt(0);
    return 0;
}

int GetObjectRotation(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetRotation() : 0.0f);
    return 0;
}

int SetObjectRotation(NPpu::CEngine* engine) {
    float rotation = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetRotation(rotation);
    }
    engine->PushNull();
    return 0;
}

int GetModelScaleX(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    engine->PushFloat(object ? object->GetModelScale().x : 1.0f);
    return 0;
}

int GetModelScaleY(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    engine->PushFloat(object ? object->GetModelScale().y : 1.0f);
    return 0;
}

int GetModelScaleZ(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    engine->PushFloat(object ? object->GetModelScale().z : 1.0f);
    return 0;
}

int SetModelScale(NPpu::CEngine* engine) {
    float scale = engine->PopFloat();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->SetModelScale(VEC3(scale, scale, scale));
    }
    engine->PushNull();
    return 0;
}

int SetModelScaleXYZ(NPpu::CEngine* engine) {
    float z = engine->PopFloat();
    float y = engine->PopFloat();
    float x = engine->PopFloat();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->SetModelScale(VEC3(x, y, z));
    }
    engine->PushNull();
    return 0;
}

int SetObjectSizeMode(NPpu::CEngine* engine) {
    int mode = engine->PopInt();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->SetSizeMode(mode);
    }
    engine->PushNull();
    return 0;
}

int GetObjectSizeMode(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        engine->PushInt(object->UsesSmallestSize());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetObjectWidthByMode(NPpu::CEngine* engine) {
    int mode = engine->PopInt();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        engine->PushFloat(object->CalcSize(mode).x);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetObjectHeight(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetSize().y : 0.0f);
    return 0;
}

int GetObjectWidth(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetSize().x : 0.0f);
    return 0;
}

int MoveObject(NPpu::CEngine* engine) {
    float angle = engine->PopFloat();
    float distance = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    bool hasMoved = false;
    if (object != NULL) {
        float sin;
        float cos;
        nw4r::math::SinCosFIdx(&sin, &cos, angle * (256.0f / 360.0f));
        VEC3 step(sin, 0.0f, cos);
        step *= distance;
        VEC3 position = object->GetCurrentPosition() + step;
        CDividedGround* ground =
            DynamicCast<CDividedGround>(static_cast<CPpuEngine*>(engine)->GetWorld()->GetGround());
        if (ground == NULL || !ground->IsOutside(position)) {
            BModelObj* modelObject = DynamicCast<BModelObj>(object);
            if (modelObject != NULL) {
                modelObject->Move(position, step);
                hasMoved = true;
            } else {
                object->SetPosition(position);
                hasMoved = true;
            }
        }
    }
    engine->PushInt(hasMoved);
    return 0;
}

static float GetWallDistance(const CBSPTree::Node* node, const VEC3& position) {
    return node->GetDistance(position);
}

// Moves the position away from the wall that is in this direction. False when it was too near.
static bool KeepFromWall(const CBSPTree* tree, VEC3& position, const VEC3& origin, const VEC3& direction,
                         float radius) {
    CBSPTree::Trace trace;
    trace.start.x = origin.x - TRACE_MARGIN * direction.x;
    trace.start.y = 1.0f;
    trace.start.z = origin.z - TRACE_MARGIN * direction.z;
    trace.direction = direction;
    if (!tree->FindHit(trace, 0.0f, TRACE_MARGIN + 2.0f * (WALL_DISTANCE + radius))) {
        return true;
    }
    float distance = GetWallDistance(trace.node, position);
    if (WALL_DISTANCE <= distance) {
        return true;
    }
    position = position + trace.node->normal * (WALL_DISTANCE - distance);
    return false;
}

int MoveObjectAlongWalls(NPpu::CEngine* engine) {
    CDividedGround* ground = DynamicCast<CDividedGround>(static_cast<CPpuEngine*>(engine)->GetWorld()->GetGround());
    CBSPTree* tree = NULL;
    if (ground != NULL) {
        tree = ground->GetTree(CDividedGround::TREE_WALLS);
    }
    if (tree == NULL) {
        return MoveObject(engine);
    }

    float angle = engine->PopFloat();
    float distance = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    bool isBlocked = true;
    if (object != NULL) {
        float sin;
        float cos;
        nw4r::math::SinCosFIdx(&sin, &cos, angle * (256.0f / 360.0f));
        VEC3 position = object->GetCurrentPosition();
        CBSPTree::Trace trace;
        float remaining = TRACE_MARGIN + distance;
        trace.start.x = position.x - TRACE_MARGIN * sin;
        trace.start.y = 1.0f;
        trace.start.z = position.z - TRACE_MARGIN * cos;
        trace.direction.x = sin;
        trace.direction.y = 0.0f;
        trace.direction.z = cos;
        // At each wall, goes on in the direction of the wall
        for (int i = 0; i < 4; i++) {
            if (!tree->FindHit(trace, 0.0f, WALL_DISTANCE + remaining)) {
                trace.start = trace.start + trace.direction * remaining;
                isBlocked = false;
                break;
            }
            float hit = trace.position - WALL_DISTANCE;
            if (remaining < hit) {
                trace.start = trace.start + trace.direction * remaining;
                isBlocked = false;
                break;
            }
            if (0.0f < hit) {
                remaining -= hit;
            }
            trace.start = trace.start + trace.direction * hit;
            if (remaining < 0.01f) {
                break;
            }
            float toWall = trace.direction.Dot(trace.node->normal);
            trace.direction = trace.direction - trace.node->normal * toWall;
            if (trace.direction.x == 0.0f && trace.direction.y == 0.0f && trace.direction.z == 0.0f) {
                break;
            }
            if (!NormalizeSafe(&trace.direction, &trace.direction)) {
                break;
            }
        }

        VEC3 target(trace.start.x, position.y, trace.start.z);
        if (!KeepFromWall(tree, target, position, VEC3(-cos, 0.0f, sin), distance)) {
            isBlocked = true;
        }
        if (!KeepFromWall(tree, target, position, VEC3(cos, 0.0f, -sin), distance)) {
            isBlocked = true;
        }
        target.y = position.y;
        BModelObj* modelObject = DynamicCast<BModelObj>(object);
        if (modelObject != NULL) {
            modelObject->Move(target, target - object->GetCurrentPosition());
        } else {
            object->SetPosition(target);
        }
    }
    engine->PushInt(!isBlocked);
    return 0;
}

int MoveObjectToWall(NPpu::CEngine* engine) {
    CDividedGround* ground = DynamicCast<CDividedGround>(static_cast<CPpuEngine*>(engine)->GetWorld()->GetGround());
    CBSPTree* tree = NULL;
    if (ground != NULL) {
        tree = ground->GetTree(CDividedGround::TREE_WALLS);
    }
    if (tree == NULL) {
        return MoveObject(engine);
    }

    float angle = engine->PopFloat();
    float distance = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    bool isBlocked = true;
    if (object != NULL) {
        float sin;
        float cos;
        nw4r::math::SinCosFIdx(&sin, &cos, angle * (256.0f / 360.0f));
        VEC3 position = object->GetCurrentPosition();
        CBSPTree::Trace trace;
        float remaining = TRACE_MARGIN + distance;
        trace.start.x = position.x - TRACE_MARGIN * sin;
        trace.start.y = 1.0f;
        trace.start.z = position.z - TRACE_MARGIN * cos;
        trace.direction.x = sin;
        trace.direction.y = 0.0f;
        trace.direction.z = cos;
        if (!tree->FindHit(trace, 0.0f, WALL_DISTANCE + remaining)) {
            trace.start = trace.start + trace.direction * remaining;
            isBlocked = false;
        } else {
            trace.start = trace.start + trace.direction * (trace.position - WALL_DISTANCE);
            isBlocked = true;
        }

        VEC3 target(trace.start.x, position.y, trace.start.z);
        if (!KeepFromWall(tree, target, target, VEC3(-cos, 0.0f, sin), distance)) {
            isBlocked = true;
        }
        if (!KeepFromWall(tree, target, target, VEC3(cos, 0.0f, -sin), distance)) {
            isBlocked = true;
        }
        target.y = position.y;
        BModelObj* modelObject = DynamicCast<BModelObj>(object);
        if (modelObject != NULL) {
            modelObject->Move(target, target - object->GetCurrentPosition());
        } else {
            object->SetPosition(target);
        }
    }
    engine->PushInt(!isBlocked);
    return 0;
}

int MoveObjectAnywhere(NPpu::CEngine* engine) {
    float angle = engine->PopFloat();
    float distance = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        float sin;
        float cos;
        nw4r::math::SinCosFIdx(&sin, &cos, angle * (256.0f / 360.0f));
        VEC3 step(sin, 0.0f, cos);
        step *= distance;
        VEC3 position = object->GetCurrentPosition() + step;
        BModelObj* modelObject = DynamicCast<BModelObj>(object);
        if (modelObject != NULL) {
            modelObject->Move(position, step);
        } else {
            object->SetPosition(position);
        }
    }
    engine->PushNull();
    return 0;
}

int WarpObject(NPpu::CEngine* engine) {
    float angle = engine->PopFloat();
    float distance = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        float sin;
        float cos;
        nw4r::math::SinCosFIdx(&sin, &cos, angle * (256.0f / 360.0f));
        VEC3 step(sin, 0.0f, cos);
        step *= distance;
        VEC3 position = object->GetCurrentPosition() + step;
        object->SetPosition(position);
    }
    engine->PushNull();
    return 0;
}

int GetObjectX(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetCurrentPosition().x : 0.0f);
    return 0;
}

int GetObjectY(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetCurrentPosition().y : 0.0f);
    return 0;
}

int GetObjectZ(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushFloat(object ? object->GetCurrentPosition().z : 0.0f);
    return 0;
}

int SetObjectZX(NPpu::CEngine* engine) {
    float x = engine->PopFloat();
    float z = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        VEC3 position;
        position.x = x;
        position.y = object->GetCurrentPosition().y;
        position.z = z;
        object->SetPosition(position);
    }
    engine->PushNull();
    return 0;
}

int SetObjectXYZ(NPpu::CEngine* engine) {
    float z = engine->PopFloat();
    float y = engine->PopFloat();
    float x = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetPosition(VEC3(x, y, z));
    }
    engine->PushNull();
    return 0;
}

int ShowObject(NPpu::CEngine* engine) {
    int isVisible = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetVisible(isVisible != 0);
    }
    engine->PushNull();
    return 0;
}

// All these distances are squared, and without the height
static float GetSquaredDistance(const VEC3& a, const VEC3& b);
static float GetSquaredDistance(const VEC2& a, const VEC2& b);
static float CalcSquaredDistance(const VEC2& a, const VEC2& b);

int FindNearestPlayerToy(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        float nearestDistance = 0.0f;
        CPlayerPii* nearest = NULL;
        for (int i = 0; i < 4; i++) {
            CPlayerPii* toy = IGameSession::GetInstance()->GetPlayer(i)->GetToy();
            if (toy != NULL) {
                float distance = GetSquaredDistance(toy->GetCurrentPosition(), object->GetCurrentPosition());
                if (nearest == NULL || (nearest != NULL && nearestDistance > distance)) {
                    nearest = toy;
                    nearestDistance = distance;
                }
            }
        }
        if (nearest != NULL) {
            engine->PushInt(nearest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

static float GetSquaredDistance(const VEC3& a, const VEC3& b) {
    return GetSquaredDistance(VEC2(a.z, a.x), VEC2(b.z, b.x));
}

static float GetSquaredDistance(const VEC2& a, const VEC2& b) {
    return CalcSquaredDistance(a, b);
}

static float CalcSquaredDistance(const VEC2& a, const VEC2& b) {
    VEC2 difference;
    return nw4r::math::VEC2LenSq(nw4r::math::VEC2Sub(&difference, &a, &b));
}

int FindNearestLivePlayerToy(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        float nearestDistance = 0.0f;
        CPlayerPii* nearest = NULL;
        for (int i = 0; i < 4; i++) {
            CPlayerPii* toy = IGameSession::GetInstance()->GetPlayer(i)->GetToy();
            if (toy != NULL) {
                float distance = GetSquaredDistance(toy->GetCurrentPosition(), object->GetCurrentPosition());
                if (toy->GetData()->GetHealth() > 0 &&
                    (nearest == NULL || (nearest != NULL && nearestDistance > distance))) {
                    nearest = toy;
                    nearestDistance = distance;
                }
            }
        }
        if (nearest != NULL) {
            engine->PushInt(nearest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int FindNearestObject(NPpu::CEngine* engine) {
    int type = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        BWorldObj* nearest = static_cast<CPpuEngine*>(engine)->GetWorld()->FindNearestObject(type, object);
        if (nearest != NULL) {
            engine->PushInt(nearest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

// The item has a value of the same type in this register
int FindNearestItem(NPpu::CEngine* engine) {
    NPpu::CValue wanted;
    engine->Pop(wanted);
    int index = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        std::vector<BWorldObj*> objects = static_cast<CPpuEngine*>(engine)->GetWorld()->GetObjects(CItem::TYPE);
        float nearestDistance = 0.0f;
        BWorldObj* nearest = NULL;
        for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
            BWorldObj* item = DynamicCast<CItem>(*it);
            if (item != NULL) {
                NPpu::CValue value = item->GetRegister(index);
                if (value.type_ == wanted.type_) {
                    float distance = GetSquaredDistance(item->GetCurrentPosition(), object->GetCurrentPosition());
                    if (nearest == NULL || (nearest != NULL && nearestDistance > distance)) {
                        nearest = item;
                        nearestDistance = distance;
                    }
                }
            }
        }
        if (nearest != NULL) {
            engine->PushInt(nearest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int FindHealthiestToyInCircle(NPpu::CEngine* engine) {
    float radius = engine->PopFloat();
    int type = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        ObjectList objects = static_cast<CPpuEngine*>(engine)->GetWorld()->FindObjectsInRing(
            type, object->GetCurrentPosition(), 0.0f, radius);
        CPii* healthiest = NULL;
        for (ObjectList::iterator it = objects.begin(); it != objects.end(); ++it) {
            if (object == *it) {
                continue;
            }
            CPii* toy = DynamicCast<CPii>(*it);
            if (toy == NULL) {
                continue;
            }
            if (toy->GetData()->GetHealth() <= 0) {
                continue;
            }
            if (healthiest == NULL || healthiest->GetData()->GetHealth() < toy->GetData()->GetHealth()) {
                healthiest = toy;
            }
        }
        if (healthiest != NULL) {
            engine->PushInt(healthiest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int FindHealthiestToyInArc(NPpu::CEngine* engine) {
    float width = engine->PopFloat();
    float direction = engine->PopFloat();
    float outerRadius = engine->PopFloat();
    float innerRadius = engine->PopFloat();
    int type = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        float halfWidth = width / 2.0f;
        float start = direction - halfWidth;
        float end = direction + halfWidth;
        ObjectList objects = static_cast<CPpuEngine*>(engine)->GetWorld()->FindObjectsInArc(
            type, object->GetCurrentPosition(), innerRadius, outerRadius, start, end);
        CPii* healthiest = NULL;
        for (ObjectList::iterator it = objects.begin(); it != objects.end(); ++it) {
            if (object == *it) {
                continue;
            }
            CPii* toy = DynamicCast<CPii>(*it);
            if (toy == NULL) {
                continue;
            }
            if (toy->GetData()->GetHealth() <= 0) {
                continue;
            }
            if (healthiest == NULL || healthiest->GetData()->GetHealth() < toy->GetData()->GetHealth()) {
                healthiest = toy;
            }
        }
        if (healthiest != NULL) {
            engine->PushInt(healthiest->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int GetAngleToObject(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (target != NULL && object != NULL) {
        const VEC3& to = target->GetCurrentPosition();
        const VEC3& from = object->GetCurrentPosition();
        float z = to.z - from.z;
        float x = to.x - from.x;
        engine->PushFloat(WrapSignedAngle(nw4r::math::Atan2Deg(x, z)));
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetAngleToZX(NPpu::CEngine* engine) {
    float x = engine->PopFloat();
    float z = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        const VEC3& from = object->GetCurrentPosition();
        float differenceZ = z - from.z;
        float differenceX = x - from.x;
        engine->PushFloat(WrapSignedAngle(nw4r::math::Atan2Deg(differenceX, differenceZ)));
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetSquaredDistanceToObject(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL && target != NULL) {
        engine->PushFloat(GetSquaredDistance(object->GetCurrentPosition(), target->GetCurrentPosition()));
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetSquaredDistanceToZX(NPpu::CEngine* engine) {
    float x = engine->PopFloat();
    float z = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        engine->PushFloat(GetSquaredDistance(object->GetCurrentPosition(), VEC3(x, 0.0f, z)));
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int SetObjectOutline(NPpu::CEngine* engine) {
    int type = engine->PopInt();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->SetOutlineType(type);
    }
    engine->PushNull();
    return 0;
}

int GetObjectOutline(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        engine->PushInt(object->GetOutlineType());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int IsObjectOutside(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    bool isOutside = true;
    if (object != NULL) {
        VEC3 position = object->GetCurrentPosition();
        CDividedGround* ground =
            DynamicCast<CDividedGround>(static_cast<CPpuEngine*>(engine)->GetWorld()->GetGround());
        if (ground != NULL && !ground->IsOutside(position)) {
            isOutside = false;
        }
    }
    engine->PushInt(isOutside);
    return 0;
}

// Not IsKindOf: the original has two versions for the toys
template <typename T> static bool IsObjectOf(const BWorldObj* object) {
    return object != NULL && (object->GetType() & T::TYPE);
}

int IsToyObject(NPpu::CEngine* engine) {
    engine->PushInt(IsObjectOf<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj()));
    return 0;
}

int IsPlayerToyObject(NPpu::CEngine* engine) {
    engine->PushInt(IsObjectOf<CPlayerPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj()));
    return 0;
}

int IsEnemyToyObject(NPpu::CEngine* engine) {
    engine->PushInt(IsObjectOf<CEnemyPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj()));
    return 0;
}

// What to do with the objects of a search. The array has the IDs and then a 0.
typedef int (*FoundFunction)(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects);
typedef int (*NoneFunction)(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity); // Without an object to search from

static int StoreObjects(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects) {
    int i = 0;
    int count = std::min(capacity - 1, static_cast<int>(objects.size()));
    const ObjectList& list = objects;
    ObjectList::const_iterator it = list.begin();
    for (; i < count; ++it, ++i) {
        ids[i].SetInt((*it)->GetID());
    }
    if (count >= 0) {
        ids[count].SetInt(0);
    }
    engine->PushInt(count);
    return 0;
}

static int StoreNone(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity) {
    if (capacity > 0) {
        ids[0].SetInt(0);
    }
    engine->PushInt(0);
    return 0;
}

// Adds them to the ones that are already in the array
static int MergeObjects(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects) {
    std::set<int> merged;
    for (int i = 0; i < capacity; ++i) {
        int id = ids[i].ToInt();
        if (id == 0) {
            break;
        }
        merged.insert(id);
    }
    const ObjectList& list = objects;
    for (ObjectList::const_iterator it = list.begin(); it != list.end(); ++it) {
        merged.insert((*it)->GetID());
    }

    int i = 0;
    int count = std::min(capacity - 1, static_cast<int>(merged.size()));
    std::set<int>::iterator it = merged.begin();
    for (; i < count; ++it, ++i) {
        ids[i].SetInt(*it);
    }
    if (count >= 0) {
        ids[count].SetInt(0);
    }
    engine->PushInt(count);
    return 0;
}

static int MergeNone(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity) {
    NPpu::CValue* id = ids;
    int count = 0;
    for (; count < capacity; ++id, ++count) {
        if (id->ToInt() == 0) {
            break;
        }
    }
    if (count == capacity && count > 0) {
        ids[count - 1].SetInt(0);
    }
    engine->PushInt(count);
    return 0;
}

static int CountObjects(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects);
static int CountNone(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity);

// The searches have a version for each use
enum SearchUse {
    SEARCH_STORE,
    SEARCH_MERGE,
};

template <int Use> static int SearchArc(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float width = engine->PopFloat();
    float outerRadius = engine->PopFloat();
    float innerRadius = engine->PopFloat();
    int type = engine->PopInt();
    int capacity = 0;
    NPpu::CValue* ids = engine->PopArray(&capacity);
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        float rotation = object->GetRotation();
        float halfWidth = width / 2.0f;
        float start = rotation - halfWidth;
        float end = rotation + halfWidth;
        ObjectList objects = engine->GetWorld()->FindObjectsInArc(type, object->GetCurrentPosition(), innerRadius,
                                                                  outerRadius, start, end);
        return onFound(engine, ids, capacity, objects);
    }
    return onNone(engine, ids, capacity);
}

static int CountInArc(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone);

int FindObjectsInArc(NPpu::CEngine* engine) {
    return SearchArc<SEARCH_STORE>(engine, StoreObjects, StoreNone);
}

int MergeObjectsInArc(NPpu::CEngine* engine) {
    return SearchArc<SEARCH_MERGE>(engine, MergeObjects, MergeNone);
}

int CountObjectsInArc(NPpu::CEngine* engine) {
    return CountInArc(engine, CountObjects, CountNone);
}

static int CountObjects(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects) {
    engine->PushInt(objects.size());
    return 0;
}

static int CountNone(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity) {
    engine->PushInt(0);
    return 0;
}

static int CountInArc(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float width = engine->PopFloat();
    float outerRadius = engine->PopFloat();
    float innerRadius = engine->PopFloat();
    int type = engine->PopInt();
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        float rotation = object->GetRotation();
        float halfWidth = width / 2.0f;
        float start = rotation - halfWidth;
        float end = rotation + halfWidth;
        ObjectList objects = engine->GetWorld()->FindObjectsInArc(type, object->GetCurrentPosition(), innerRadius,
                                                                  outerRadius, start, end);
        return onFound(engine, NULL, 0, objects);
    }
    return onNone(engine, NULL, 0);
}

template <int Use> static int SearchCircle(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float outerRadius = engine->PopFloat();
    float innerRadius = engine->PopFloat();
    int type = engine->PopInt();
    int capacity = 0;
    NPpu::CValue* ids = engine->PopArray(&capacity);
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        ObjectList objects =
            engine->GetWorld()->FindObjectsInRing(type, object->GetCurrentPosition(), innerRadius, outerRadius);
        return onFound(engine, ids, capacity, objects);
    }
    return onNone(engine, ids, capacity);
}

static int CountInCircle(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone);

int FindObjectsInCircle(NPpu::CEngine* engine) {
    return SearchCircle<SEARCH_STORE>(engine, StoreObjects, StoreNone);
}

int MergeObjectsInCircle(NPpu::CEngine* engine) {
    return SearchCircle<SEARCH_MERGE>(engine, MergeObjects, MergeNone);
}

int CountObjectsInCircle(NPpu::CEngine* engine) {
    return CountInCircle(engine, CountObjects, CountNone);
}

static int CountInCircle(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float outerRadius = engine->PopFloat();
    float innerRadius = engine->PopFloat();
    int type = engine->PopInt();
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        ObjectList objects =
            engine->GetWorld()->FindObjectsInRing(type, object->GetCurrentPosition(), innerRadius, outerRadius);
        return onFound(engine, NULL, 0, objects);
    }
    return onNone(engine, NULL, 0);
}

template <int Use> static int SearchRect(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float width = engine->PopFloat();
    float front = engine->PopFloat();
    float back = engine->PopFloat();
    int type = engine->PopInt();
    int capacity = 0;
    NPpu::CValue* ids = engine->PopArray(&capacity);
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        ObjectList objects = engine->GetWorld()->FindObjectsInRect(
            type, object->GetCurrentPosition(), object->GetRotation(), back, front, -width / 2.0f, width / 2.0f);
        return onFound(engine, ids, capacity, objects);
    }
    return onNone(engine, ids, capacity);
}

static int CountInRect(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone);

int FindObjectsInRect(NPpu::CEngine* engine) {
    return SearchRect<SEARCH_STORE>(engine, StoreObjects, StoreNone);
}

int MergeObjectsInRect(NPpu::CEngine* engine) {
    return SearchRect<SEARCH_MERGE>(engine, MergeObjects, MergeNone);
}

int CountObjectsInRect(NPpu::CEngine* engine) {
    return CountInRect(engine, CountObjects, CountNone);
}

static int CountInRect(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    float width = engine->PopFloat();
    float front = engine->PopFloat();
    float back = engine->PopFloat();
    int type = engine->PopInt();
    BWorldObj* object = engine->PopWorldObj();
    if (object != NULL) {
        ObjectList objects = engine->GetWorld()->FindObjectsInRect(
            type, object->GetCurrentPosition(), object->GetRotation(), back, front, -width / 2.0f, width / 2.0f);
        return onFound(engine, NULL, 0, objects);
    }
    return onNone(engine, NULL, 0);
}

int GetObjectParent(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        BWorldObj* parent = object->GetParent();
        if (parent != NULL) {
            engine->PushInt(parent->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int SetObjectParent(NPpu::CEngine* engine) {
    BWorldObj* parent = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        if (parent != NULL) {
            object->SetParent(parent->shared_from_this());
        } else {
            object->SetParent(std::tr1::shared_ptr<BWorldObj>(0));
        }
    }
    engine->PushNull();
    return 0;
}

int GetObjectRegister(NPpu::CEngine* engine) {
    u32 index = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        engine->Push(object->GetRegister(index));
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int SetObjectRegister(NPpu::CEngine* engine) {
    NPpu::CValue value;
    engine->Pop(value);
    u32 index = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetRegister(index, value);
    }
    engine->PushNull();
    return 0;
}

// The values that the next new object receives
int GetNewObjectRegister(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    u32 index = engine->PopInt();
    engine->Push(engine->GetRegister()->Get(index));
    return 0;
}

int SetNewObjectRegister(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    NPpu::CValue value;
    engine->Pop(value);
    u32 index = engine->PopInt();
    engine->GetRegister()->Set(index, value);
    engine->PushNull();
    return 0;
}

int IsObjectVisible(NPpu::CEngine* engine) {
    bool isVisible = false;
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        isVisible = object->IsVisible();
    }
    engine->PushInt(isVisible);
    return 0;
}

int ShowObjectInMiniMap(NPpu::CEngine* engine) {
    int isVisible = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetMapMarkerEnabled(isVisible != 0);
    }
    engine->PushNull();
    return 0;
}

int SetObjectWaitsForScreens(NPpu::CEngine* engine) {
    bool waits = engine->PopInt() != 0;
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetWaitsForScreens(waits);
    }
    engine->PushNull();
    return 0;
}

// This one and the next ones leave two values in the stack
int DoesObjectWaitForScreens(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushInt(object != NULL ? object->WaitsForScreens() : true);
    engine->PushNull();
    return 0;
}

int SetObjectStopsWithHits(NPpu::CEngine* engine) {
    bool stops = engine->PopInt() != 0;
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetStopsWithHits(stops);
    }
    engine->PushNull();
    return 0;
}

int DoesObjectStopWithHits(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushInt(object != NULL ? object->StopsWithHits() : true);
    engine->PushNull();
    return 0;
}

int SetObjectNeverPauses(NPpu::CEngine* engine) {
    bool neverPauses = engine->PopInt() != 0;
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        object->SetNeverPauses(neverPauses);
    }
    engine->PushNull();
    return 0;
}

int DoesObjectNeverPause(NPpu::CEngine* engine) {
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    engine->PushInt(object != NULL ? object->NeverPauses() : true);
    engine->PushNull();
    return 0;
}

int CountWorldObjects(NPpu::CEngine* engine) {
    u32 type = engine->PopInt();
    engine->PushInt(static_cast<CPpuEngine*>(engine)->GetWorld()->CountObjects(type));
    return 0;
}

// Does nothing in this game
int IgnoreArgument(NPpu::CEngine* engine) {
    engine->Drop(1);
    engine->PushNull();
    return 0;
}
