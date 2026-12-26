#include "game/ui/IMiniMap.h"

#include <algorithm>
#include <string>
#include <vector>

#include "game/graphics/COffScreenTexture.h"
#include "game/graphics/Display.h"
#include "game/io/CFileData.h"
#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/ui/CDisplayPhaseCtrl.h"
#include "game/ui/CLayout.h"
#include "game/ui/CMiniMapMarker.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "game/world/BWorldObj.h"
#include "game/world/MapDesc.h"
#include "game/world/StageDesc.h"

class CMiniMap : public IMiniMap {
public:
    CMiniMap() : display_(&layout_) {}

    virtual void Calc();
    virtual void CalcView();
    virtual void Draw();
    virtual void Show();
    virtual void Hide();

    void Load(MapDesc* mapDesc, BWorld* world, float height, bool background);

private:
    // Moves the map and the markers to have what the camera sees in the center
    void Update(BWorldCamera* worldCamera, std::vector<BWorldObj*>& objects, std::vector<CMiniMapMarker*>& markers);

    CDisplayPhaseCtrl display_;
    std::tr1::shared_ptr<CFileData> file_;
    CLayout mapLayout_; // The picture of the whole map, drawn in the texture
    nw4r::math::VEC2 mapSize_;
    COffScreenTexture texture_;
    CLayout layout_; // What the player sees
    std::tr1::weak_ptr<BWorld> world_;
    float height_; // Of the ground
};

namespace {

// The markers with a higher type stay over the others
bool ComesBefore(const CMiniMapMarker* a, const CMiniMapMarker* b) {
    if (a == b) {
        return false;
    }
    if (a->GetType() != b->GetType()) {
        return a->GetType() < b->GetType();
    }
    return a < b;
}

} // namespace

inline void CMiniMap::Update(BWorldCamera* worldCamera, std::vector<BWorldObj*>& objects,
                             std::vector<CMiniMapMarker*>& markers) {
    nw4r::g3d::Camera camera = worldCamera->GetG3dCamera();
    nw4r::math::MTX34 view;
    nw4r::math::MTX34 inverse;
    camera.GetCameraMtx(&view);
    if (PSMTXInverse(view, inverse)) {
        nw4r::math::VEC3 direction(0.0f, 0.0f, -1.0f);
        nw4r::math::VEC3 eye;
        nw4r::math::PLANE ground;
        nw4r::math::VEC3 center;
        PSMTXMultVec(inverse, direction, direction);
        camera.GetPosition(&eye);
        nw4r::math::LINE3 line(eye, direction - eye);
        nw4r::math::VEC3Normalize(&line.direction, &line.direction);
        ground.normal = nw4r::math::VEC3(0.0f, 1.0f, 0.0f);
        ground.distance = -height_;
        if (nw4r::math::IntersectionLine3Plane(&line, &ground, NULL, &center) == nw4r::math::INTERSECTION_1) {
            u16 width = texture_.GetWidth();
            u16 height = texture_.GetHeight();
            nw4r::lyt::Pane* map = mapLayout_.FindPane("map");
            float mapWidth = width * (mapSize_.x / 15.0f);
            float mapHeight = height * (mapSize_.y / 15.0f);
            nw4r::lyt::Size size;
            size.width = mapWidth;
            size.height = mapHeight;
            map->SetSize(size);

            nw4r::math::VEC3 translation;
            translation.x = (width / 2) * (-center.x / 15.0f);
            translation.y = (height / 2) * (center.z / 15.0f);
            translation.z = 0.0f;
            map->SetTranslate(translation);
            for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
                BWorldObj* object = *it;
                if (object->IsVisible()) {
                    CMiniMapMarker* marker = object->GetMapMarker();
                    if (marker) {
                        nw4r::math::VEC3 position = object->GetCurrentPosition();
                        translation.x = (width / 2) * ((position.x - center.x) / 15.0f);
                        translation.y = (height / 2) * (-(position.z - center.z) / 15.0f);
                        translation.z = 0.0f;
                        marker->GetPane()->SetTranslate(translation);
                        markers.push_back(marker);
                    }
                }
            }
        }
    }
}

inline void CMiniMap::Load(MapDesc* mapDesc, BWorld* world, float height, bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    mapLayout_.Load(gCommonLayoutPaths, "minimap_map", fonts, background);
    layout_.Load(gCommonLayoutPaths, "minimap", fonts, background);
    {
        // Some maps have another picture for each rank
        int map = mapDesc->params.Get(0).ToInt();
        std::string area = gStageAreas[mapDesc->index.stage].name;
        std::string rank = gStageRanks[mapDesc->index.area].name;
        std::string number = FormatString("%02d", map);
        std::string archive = "5:/stage/" + area + "/" + number + ".arc";
        std::tr1::shared_ptr<CFileData> file =
            LoadResourceFile((archive + "/minimap_" + rank + number + ".tpl").c_str(), 0, background);
        if (!(file && file->IsLoaded())) {
            file = LoadFile((archive + "/minimap_" + number + ".tpl").c_str(), 0, background);
        }
        file_ = file;
    }

    nw4r::lyt::TexMap texture;
    nw4r::ut::Rect rect = mapLayout_.GetLayout()->GetLayoutRect();
    u16 textureWidth = rect.right - rect.left;
    u16 textureHeight = rect.top - rect.bottom;
    texture_.Create(textureWidth, textureHeight, GX_TF_RGB5A3, GX_CLAMP, GX_LINEAR);
    texture.SetImage(texture_.GetImage());
    texture.SetSize(textureWidth, textureHeight);
    texture.SetTexelFormat(texture_.GetFormat());
    mapSize_.x = textureWidth / 10.0f;
    mapSize_.y = textureHeight / 10.0f;
    layout_.FindPane("map")->GetMaterial()->GetTexMapAry()[0] = texture;

    nw4r::lyt::TexMap picture;
    picture.Set(static_cast<TPLPalette*>(file_->GetData()), 0);
    mapLayout_.FindPane("map")->GetMaterial()->GetTexMapAry()[0] = picture;
    world_ = world->shared_from_this();
    height_ = height;
}

std::tr1::shared_ptr<IMiniMap> IMiniMap::Create(MapDesc* mapDesc, BWorld* world, float height, bool background) {
    std::tr1::shared_ptr<CMiniMap> miniMap(new CMiniMap);
    miniMap->Load(mapDesc, world, height, background);
    return miniMap;
}

inline void CMiniMap::Show() {
    display_.Show();
}

inline void CMiniMap::Hide() {
    display_.Hide();
}

inline void CMiniMap::Calc() {
    display_.Calc();
    layout_.Calc();
    mapLayout_.Calc();
}

inline void CMiniMap::Draw() {
    if (display_.IsVisible()) {
        layout_.Draw();
    }
}

inline void CMiniMap::CalcView() {
    std::vector<CMiniMapMarker*> markers;
    {
        std::tr1::shared_ptr<BWorld> world = world_.lock();
        if (world) {
            BWorldCamera* camera = world->GetCurrentCamera();
            if (camera) {
                {
                    std::vector<BWorldObj*> objects = world->GetObjects(BWorldObj::TYPE_ANY);
                    Update(camera, objects, markers);
                }
                std::sort(markers.begin(), markers.end(), ComesBefore);
            }
        }
    }

    u16 width = texture_.GetWidth();
    u16 height = texture_.GetHeight();
    nw4r::math::VEC2 size(width, height);
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    Display::ResetState();
    Display::SetPixelFormat(GX_PF_RGBA6_Z24, GX_ZC_LINEAR);
    mapLayout_.CalculateMtx(true);
    mapLayout_.Draw(size);
    for (std::vector<CMiniMapMarker*>::iterator it = markers.begin(); it != markers.end(); ++it) {
        (*it)->GetLayout().CalculateMtx(true);
        (*it)->GetLayout().Draw(size);
    }
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    texture_.CopyFromEFB(true);
}
