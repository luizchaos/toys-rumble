// The functions that the scripts use for the cameras of the stages
#include <algorithm>
#include <vector>

#include "game/core/Math.h"
#include "game/graphics/Screen.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/CPlayerPii.h"
#include "game/world/BWorld.h"
#include "game/world/CDividedGround.h"
#include "game/world/CStageCamera.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"
#include "revolution/sc.h"

using nw4r::g3d::Camera;
using nw4r::g3d::CameraData;
using nw4r::math::MTX34;
using nw4r::math::PLANE;
using nw4r::math::VEC3;

// The functions of this file call each other, and the ones of the headers too
#pragma dont_inline on

static CStageCamera* PopStageCamera(CPpuEngine* engine) {
    return DynamicCast<CStageCamera>(engine->PopWorldObj());
}

int CreateStageCamera(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CStageCamera> camera(new CStageCamera(CStageCamera::TYPE));
    camera->SwapRegister(game->GetRegister());
    BWorld* world = game->GetWorld();
    if (world->Add(camera)) {
        world->SetCurrentCamera(camera);
        camera->LoadScript(std::tr1::shared_ptr<CPpuEnv>());
        engine->PushInt(camera->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int CreateWorldCamera(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<BWorldCamera> camera(new BWorldCamera(BWorldCamera::TYPE));
    camera->SwapRegister(game->GetRegister());
    BWorld* world = game->GetWorld();
    if (world->Add(camera)) {
        world->SetCurrentCamera(camera);
        engine->PushInt(camera->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int PushCurrentCamera(NPpu::CEngine* engine) {
    BWorldCamera* camera = static_cast<CPpuEngine*>(engine)->GetWorld()->GetCurrentCamera();
    if (camera != NULL) {
        engine->PushInt(camera->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

// The vector for up is optional
int SetCameraTarget(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    Camera::PostureInfo posture;
    posture.up.z = count >= 7 ? engine->PopFloat() : 0.0f;
    posture.up.y = count >= 6 ? engine->PopFloat() : 1.0f;
    posture.up.x = count >= 5 ? engine->PopFloat() : 0.0f;
    posture.target.z = engine->PopFloat();
    posture.target.y = engine->PopFloat();
    posture.target.x = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        posture.type = Camera::POSTURE_LOOKAT;
        camera.SetPosture(posture);
    }
    engine->PushNull();
    return 0;
}

int SetCameraRotation(NPpu::CEngine* engine) {
    Camera::PostureInfo posture;
    posture.rotation.z = engine->PopFloat();
    posture.rotation.y = engine->PopFloat();
    posture.rotation.x = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        posture.type = Camera::POSTURE_ROTATE;
        camera.SetPosture(posture);
    }
    engine->PushNull();
    return 0;
}

// The angle around the line to the target is optional
int SetCameraAim(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    Camera::PostureInfo posture;
    posture.twist = count >= 5 ? engine->PopFloat() : 0.0f;
    posture.target.z = engine->PopFloat();
    posture.target.y = engine->PopFloat();
    posture.target.x = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        posture.type = Camera::POSTURE_AIM;
        camera.SetPosture(posture);
    }
    engine->PushNull();
    return 0;
}

int SetCameraFovY(NPpu::CEngine* engine) {
    float fovY = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        CameraData& data = camera.ref();
        camera.SetPerspective(fovY, data.aspect, data.near, data.far);
    }
    engine->PushNull();
    return 0;
}

int SetCameraNear(NPpu::CEngine* engine) {
    float near = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        CameraData& data = camera.ref();
        camera.SetPerspective(data.fovY, data.aspect, near, data.far);
    }
    engine->PushNull();
    return 0;
}

int SetCameraFar(NPpu::CEngine* engine) {
    float far = engine->PopFloat();
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        CameraData& data = camera.ref();
        camera.SetPerspective(data.fovY, data.aspect, data.near, far);
    }
    engine->PushNull();
    return 0;
}

int GetCameraPostureType(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushInt(posture.type);
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetCameraUpX(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.up.x);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraUpY(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.up.y);
    } else {
        engine->PushFloat(1.0f);
    }
    return 0;
}

int GetCameraUpZ(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.up.z);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraTargetX(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.target.x);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraTargetY(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.target.y);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraTargetZ(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.target.z);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraRotationX(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.rotation.x);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraRotationY(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.rotation.y);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraRotationZ(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.rotation.z);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraTwist(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        Camera::PostureInfo posture;
        camera.GetPosture(&posture);
        engine->PushFloat(posture.twist);
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraFovY(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        engine->PushFloat(camera.ref().fovY);
    } else {
        engine->PushFloat(20.256166f);
    }
    return 0;
}

int GetCameraNear(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        engine->PushFloat(camera.ref().near);
    } else {
        engine->PushFloat(0.01f);
    }
    return 0;
}

// Gives the angle and not the distance, probably a mistake of the game
int GetCameraFar(NPpu::CEngine* engine) {
    CStageCamera* object = PopStageCamera(static_cast<CPpuEngine*>(engine));
    if (object != NULL) {
        Camera camera = object->GetG3dCamera();
        engine->PushFloat(camera.ref().fovY);
    } else {
        engine->PushFloat(1000.0f);
    }
    return 0;
}

// The place of the ground (height 0) in a corner of the part of the picture that no TV hides. x and y are 1 or -1.
static bool FindSafeCorner(NPpu::CValue* result, BWorldCamera* camera, u32 aspectRatio, int x, int y) {
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    u16 width;
    u16 height;
    Screen::GetSafeSize(&width, &height, mode->viTVmode, aspectRatio);
    float pixelAspect = Screen::GetPixelAspectRatio(mode->viTVmode, aspectRatio);

    CameraData& data = camera->GetG3dCamera().ref();
    float bottom;
    float top;
    switch (data.flags & (CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO)) {
        case CameraData::FLAG_FRUSTUM:
            top = data.top;
            bottom = data.bottom;
            break;
        case CameraData::FLAG_PERSPECTIVE:
            top = nw4r::math::TanDeg(0.5f * data.fovY);
            top *= data.near;
            bottom = -top;
            break;
    }

    float scale = (top - bottom) / mode->viHeight / 2.0f;
    float halfHeight = height * scale;
    float near = data.near;
    float halfWidth = scale * (width * pixelAspect);

    MTX34 view;
    camera->GetG3dCamera().GetCameraMtx(&view);
    MTX34 inverse;
    if (!Invert(&inverse, &view)) {
        return false;
    }

    VEC3 corner(x * halfWidth, y * halfHeight, -near);
    VEC3 nearPosition = Transform(inverse, corner);
    VEC3 eye = Transform(inverse, VEC3(0.0f, 0.0f, 0.0f));
    nw4r::math::RAY3 ray(eye, nearPosition - eye, false);
    PLANE ground(0.0f, 1.0f, 0.0f, 0.0f, true);
    VEC3 position;
    if (nw4r::math::IntersectionRay3Plane(&ray, &ground, NULL, &position) != nw4r::math::INTERSECTION_1) {
        return false;
    }
    result[0].SetFloat(position.x);
    result[1].SetFloat(position.y);
    result[2].SetFloat(position.z);
    return true;
}

int GetCameraCorner(NPpu::CEngine* engine) {
    NPpu::CValue* result = engine->PopReference();
    int corner = engine->PopInt();
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    bool isFound;
    switch (corner) {
        case 0:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_4_3, 1, 1);
            break;
        case 1:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_4_3, -1, 1);
            break;
        case 2:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_4_3, -1, -1);
            break;
        case 3:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_4_3, 1, -1);
            break;
        case 4:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_16_9, 1, 1);
            break;
        case 5:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_16_9, -1, 1);
            break;
        case 6:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_16_9, -1, -1);
            break;
        case 7:
            isFound = FindSafeCorner(result, camera, SC_ASPECT_RATIO_16_9, 1, -1);
            break;
        default:
            isFound = false;
            break;
    }
    engine->PushInt(isFound);
    return 0;
}

int IsWideScreen(NPpu::CEngine* engine) {
    engine->PushInt(SCGetAspectRatio() == SC_ASPECT_RATIO_16_9);
    return 0;
}

// The part of the picture that no TV hides, in the near plane of the camera
struct SafeFrame {
    float top;
    float bottom;
    float left;
    float right;
    float near;
    float far;
};

// The sides of the last frame, from the point of view of the camera
struct SafeFrameSides {
    u8 aspectRatio;
    u32 flags;
    float top;
    float bottom;
    float fovY;
    float near;
    PLANE sides[4];
};

static SafeFrameSides gSafeFrameSides = {255};

static SafeFrame GetSafeFrame(BWorldCamera* camera, u32 aspectRatio) {
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    u16 width;
    u16 height;
    Screen::GetSafeSize(&width, &height, mode->viTVmode, aspectRatio);
    float pixelAspect = Screen::GetPixelAspectRatio(mode->viTVmode, aspectRatio);

    CameraData& data = camera->GetG3dCamera().ref();
    float bottom;
    float top;
    switch (data.flags & (CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO)) {
        case CameraData::FLAG_FRUSTUM:
            top = data.top;
            bottom = data.bottom;
            break;
        case CameraData::FLAG_PERSPECTIVE:
            top = nw4r::math::TanDeg(0.5f * data.fovY);
            top *= data.near;
            bottom = -top;
            break;
    }

    SafeFrame frame;
    frame.near = data.near;
    float scale = (top - bottom) / mode->viHeight / 2.0f;
    frame.far = data.far;
    float halfHeight = height * scale;
    float halfWidth = scale * (width * pixelAspect);
    frame.top = halfHeight;
    frame.bottom = -halfHeight;
    frame.left = -halfWidth;
    frame.right = halfWidth;
    return frame;
}

// False when the points are in a line
static bool SetPlane(PLANE* plane, const VEC3& a, const VEC3& b, const VEC3& c) {
    VEC3 normal = Cross(c - a, b - a);
    if (normal.x == 0.0f && normal.y == 0.0f && normal.z == 0.0f) {
        return false;
    }
    if (!NormalizeSafe(&normal, &normal)) {
        return false;
    }
    float distance = -normal.Dot(a);
    plane->normal = normal;
    plane->distance = distance;
    return true;
}

static bool IsInFront(const VEC3& position, const PLANE& plane, float margin) {
    float offset = -plane.distance;
    return -margin <= position.Dot(plane.normal) - offset;
}

static int IsObjectInSafeFrame(NPpu::CEngine* engine, u32 aspectRatio) {
    float margin = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    bool result = false;
    if (object != NULL && camera != NULL) {
        CameraData& data = camera->GetG3dCamera().ref();
        if (aspectRatio == gSafeFrameSides.aspectRatio && data.flags == gSafeFrameSides.flags &&
            data.top == gSafeFrameSides.top && data.bottom == gSafeFrameSides.bottom &&
            data.fovY == gSafeFrameSides.fovY && data.near == gSafeFrameSides.near) {
            result = true;
        } else {
            SafeFrame frame = GetSafeFrame(camera, aspectRatio);
            VEC3 origin(0.0f, 0.0f, 0.0f);
            VEC3 topLeft(frame.left, frame.top, frame.near);
            VEC3 bottomLeft(frame.left, frame.bottom, frame.near);
            VEC3 topRight(frame.right, frame.top, frame.near);
            VEC3 bottomRight(frame.right, frame.bottom, frame.near);
            PLANE left;
            PLANE top;
            PLANE right;
            PLANE bottom;
            if (SetPlane(&left, origin, topLeft, bottomLeft) && SetPlane(&top, origin, topRight, topLeft) &&
                SetPlane(&right, origin, bottomRight, topRight) && SetPlane(&bottom, origin, bottomLeft, bottomRight)) {
                gSafeFrameSides.aspectRatio = aspectRatio;
                gSafeFrameSides.flags = data.flags;
                gSafeFrameSides.top = data.top;
                gSafeFrameSides.bottom = data.bottom;
                gSafeFrameSides.fovY = data.fovY;
                gSafeFrameSides.near = data.near;
                gSafeFrameSides.sides[0] = left;
                gSafeFrameSides.sides[1] = top;
                gSafeFrameSides.sides[2] = right;
                gSafeFrameSides.sides[3] = bottom;
                result = true;
            }
        }

        if (result) {
            MTX34 view;
            camera->GetG3dCamera().GetCameraMtx(&view);
            VEC3 position = Transform(view, object->GetCurrentPosition());
            result = false;
            if (IsInFront(position, gSafeFrameSides.sides[0], margin) &&
                IsInFront(position, gSafeFrameSides.sides[1], margin) &&
                IsInFront(position, gSafeFrameSides.sides[2], margin) &&
                IsInFront(position, gSafeFrameSides.sides[3], margin)) {
                result = true;
            }
        }
    }
    engine->PushInt(result);
    return 0;
}

int IsObjectOnScreen(NPpu::CEngine* engine) {
    u8 aspectRatio = SCGetAspectRatio();
    return IsObjectInSafeFrame(engine, aspectRatio);
}

int IsObjectOnNormalScreen(NPpu::CEngine* engine) {
    return IsObjectInSafeFrame(engine, SC_ASPECT_RATIO_4_3);
}

int IsObjectOnWideScreen(NPpu::CEngine* engine) {
    return IsObjectInSafeFrame(engine, SC_ASPECT_RATIO_16_9);
}

// Where the line from the camera to the position arrives at this height
static VEC3 ProjectToHeight(const MTX34& inverseView, const VEC3& viewPosition, float height) {
    VEC3 eye = Transform(inverseView, VEC3(0.0f, 0.0f, 0.0f));
    VEC3 position = Transform(inverseView, viewPosition);
    VEC3 direction = position - eye;
    if (0.0f == direction.y) {
        return VEC3(position.x, height, position.z);
    }
    float t = (height - eye.y) / direction.y;
    return VEC3(eye.x + direction.x * t, height, eye.z + direction.z * t);
}

// Finds the place that the camera has to follow so that the toys of all the players stay in the picture.
// Goes back up to a limit, and then holds the toys that try to leave.
class PlayerFraming {
public:
    PlayerFraming();

    bool Calc(BWorldCamera* camera, u32 aspectRatio, float maxDistance, float margin) {
        if (camera == NULL) {
            return false;
        }
        camera->GetG3dCamera().GetCameraMtx(&view_);
        if (!Invert(&inverseView_, &view_)) {
            return false;
        }
        SafeFrame frame = GetSafeFrame(camera, aspectRatio);
        float scale = 1.0f / -frame.near;
        top_ = scale * frame.top;
        bottom_ = scale * frame.bottom;
        left_ = scale * frame.left;
        right_ = scale * frame.right;
        innerTop_ = margin * top_;
        innerBottom_ = margin * bottom_;
        innerLeft_ = margin * left_;
        innerRight_ = margin * right_;
        maxDistance_ = maxDistance;
        distance_ = 0.0f;
        count_ = 0;
        sum_ = VEC3(0.0f, 0.0f, 0.0f);
        hasMovedBack_ = false;
        ground_ = DynamicCast<CDividedGround>(camera->GetWorld()->GetGround());
        center_ = VEC3(0.0f, 0.0f, 0.0f);
        return PlaceToys();
    }

    const VEC3& GetCenter() const { return center_; }
    float GetDistance() const { return distance_; } // How much the camera has to go back
    bool HasMovedBack() const { return hasMovedBack_; }

private:
    enum Result {
        RESULT_INSIDE,
        RESULT_BEHIND, // The camera
        RESULT_MOVED,
        RESULT_BLOCKED, // The nearest place of the picture is outside the ground
    };

    bool PlaceToys() {
        CPlayerPii* first = NULL;
        VEC3 firstPosition;
        std::vector<CPlayerPii*> blocked;
        blocked.reserve(4);

        for (int i = 0; i < 4; i++) {
            CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
            if (!player->HasJoined()) {
                continue;
            }
            CPlayerPii* toy = player->GetToy();
            if (toy == NULL) {
                continue;
            }

            VEC3 viewPosition;
            VEC3 worldPosition;
            VEC3 position;
            position = toy->GetCurrentPosition();
            for (u32 step = 0;;) {
                switch (PlaceToy(&viewPosition, &worldPosition, position)) {
                    case RESULT_BEHIND:
                        goto next;
                    case RESULT_MOVED:
                        toy->SetPosition(worldPosition);
                        break;
                    case RESULT_BLOCKED: {
                        // Tries the places where it was before
                        const std::deque<VEC3>& positions = toy->GetLastPositions();
                        if (positions.size() <= step) {
                            blocked.push_back(toy);
                            goto next;
                        }
                        position = positions[positions.size() - step - 1];
                        step++;
                        continue;
                    }
                }
                sum_ += viewPosition;
                count_++;
                if (first == NULL) {
                    first = toy;
                    firstPosition = viewPosition;
                }
                break;
            }
        next:;
        }

        // The ones without a place go to the first toy
        if (blocked.size()) {
            if (count_ == 0) {
                first = blocked.back();
                blocked.pop_back();
                while (blocked.size()) {
                    CPlayerPii* toy = blocked.back();
                    blocked.pop_back();
                    toy->SetPosition(VEC3(first->GetCurrentPosition().x, toy->GetCurrentPosition().y,
                                          first->GetCurrentPosition().z));
                }
                center_ = first->GetCurrentPosition();
                center_.y = 0.0f;
                return true;
            }
            while (blocked.size()) {
                CPlayerPii* toy = blocked.back();
                blocked.pop_back();
                toy->SetPosition(
                    VEC3(first->GetCurrentPosition().x, toy->GetCurrentPosition().y, first->GetCurrentPosition().z));
                sum_ += firstPosition;
                count_++;
            }
        }

        if (count_ <= 0) {
            return false;
        }
        center_ = ProjectToHeight(inverseView_, sum_ / count_, 0.0f);
        return true;
    }

    Result PlaceToy(VEC3* viewPosition, VEC3* worldPosition, const VEC3& position) {
        *viewPosition = Transform(view_, position);
        if (0.0f <= viewPosition->z) {
            return RESULT_BEHIND;
        }
        *viewPosition = *viewPosition * (-1.0f / viewPosition->z);
        if (distance_ <= maxDistance_) {
            float top = viewPosition->z - viewPosition->y / innerTop_;
            float bottom = viewPosition->z - viewPosition->y / innerBottom_;
            float left = viewPosition->z - viewPosition->x / innerLeft_;
            float right = viewPosition->z - viewPosition->x / innerRight_;
            float distance = std::max(std::max(top, bottom), std::max(left, right));
            if (0.0f < distance) {
                hasMovedBack_ = true;
            }
            distance_ = std::min(std::max(distance_, distance), maxDistance_);
        }

        float depth = viewPosition->z - distance_;
        bool hasMoved = false;
        float limit = depth * top_;
        if (limit < viewPosition->y) {
            viewPosition->y = limit;
            hasMoved = true;
        } else {
            limit = depth * bottom_;
            if (viewPosition->y < limit) {
                viewPosition->y = limit;
                hasMoved = true;
            }
        }
        limit = depth * right_;
        if (limit < viewPosition->x) {
            viewPosition->x = limit;
            hasMoved = true;
        } else {
            limit = depth * left_;
            if (viewPosition->x < limit) {
                viewPosition->x = limit;
                hasMoved = true;
            }
        }
        if (!hasMoved) {
            return RESULT_INSIDE;
        }
        *worldPosition = ProjectToHeight(inverseView_, *viewPosition, position.y);
        if (ground_ != NULL && !ground_->IsOutside(*worldPosition)) {
            return RESULT_MOVED;
        }
        return RESULT_BLOCKED;
    }

    MTX34 view_;
    MTX34 inverseView_;
    float top_; // The edges of the picture at the distance 1
    float bottom_;
    float left_;
    float right_;
    float innerTop_; // The camera goes back when a toy passes these ones
    float innerBottom_;
    float innerLeft_;
    float innerRight_;
    float maxDistance_;
    float distance_;
    int count_;
    VEC3 sum_; // Of the positions from the point of view of the camera
    bool hasMovedBack_;
    VEC3 center_;
    CDividedGround* ground_;
};

int FramePlayers(NPpu::CEngine* engine) {
    float margin = engine->PopFloat();
    float maxDistance = engine->PopFloat();
    NPpu::CValue* hasMovedBack = engine->PopReference();
    NPpu::CValue* distance = engine->PopReference();
    NPpu::CValue* center = engine->PopReference();
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());

    PlayerFraming framing;
    u8 aspectRatio = SCGetAspectRatio();
    if (framing.Calc(camera, aspectRatio, maxDistance, margin)) {
        center[0].SetFloat(framing.GetCenter().x);
        center[1].SetFloat(framing.GetCenter().y);
        center[2].SetFloat(framing.GetCenter().z);
        distance->SetFloat(framing.GetDistance());
        hasMovedBack->SetInt(framing.HasMovedBack());
        engine->PushInt(1);
    } else {
        engine->PushInt(0);
    }
    return 0;
}

inline PlayerFraming::PlayerFraming() {}
