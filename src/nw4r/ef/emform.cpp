#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

static EmitterFormDisc sDisc;
static EmitterFormLine sLine;
static EmitterFormCylinder sCylinder;
static EmitterFormSphere sSphere;
static EmitterFormTorus sTorus;
static EmitterFormCube sCube;
static EmitterFormPoint sPoint;

EmitterForm* EmitFormBuilder::Create(EmitFormType type) {
    switch (type) {
    case EMIT_FORM_DISC:
        return &sDisc;
    case EMIT_FORM_LINE:
        return &sLine;
    case EMIT_FORM_CYLINDER:
        return &sCylinder;
    case EMIT_FORM_SPHERE:
        return &sSphere;
    case EMIT_FORM_TORUS:
        return &sTorus;
    case EMIT_FORM_CUBE:
        return &sCube;
    case EMIT_FORM_POINT:
        return &sPoint;
    default:
        return NULL;
    }
}

} // namespace ef
} // namespace nw4r
