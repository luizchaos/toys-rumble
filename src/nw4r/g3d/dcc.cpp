#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void CalcTexMtx(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags,
                TexSrtTypedef::TexMatrixMode mode) {
    bool isIdentity = true;
    if (mode == TexSrtTypedef::TEXMATRIXMODE_MAYA) {
        isIdentity = !detail::dcc::CalcTexMtx_Maya(matrix, isSet, srt, flags);
    } else if (mode == TexSrtTypedef::TEXMATRIXMODE_XSI) {
        isIdentity = !detail::dcc::CalcTexMtx_Xsi(matrix, isSet, srt, flags);
    } else {
        isIdentity = !detail::dcc::CalcTexMtx_3dsmax(matrix, isSet, srt, flags);
    }
    if (isIdentity && isSet) {
        math::MTX34Identity(matrix);
    }
}

void CalcTexMtx(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags) {
    bool isIdentity = true;
    isIdentity = !detail::dcc::CalcTexMtx_Basic(matrix, isSet, srt, flags);
    if (isIdentity && isSet) {
        math::MTX34Identity(matrix);
    }
}

} // namespace g3d
} // namespace nw4r
