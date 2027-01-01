#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

DrawStrategy* DrawStrategyBuilder::Create(u32 type) {
    static DrawBillboardStrategy billboard;
    static DrawDirectionalStrategy directional;
    static DrawFreeStrategy free;
    static DrawLineStrategy line;
    static DrawPointStrategy point;
    static DrawStripeStrategy stripe;
    static DrawSmoothStripeStrategy smoothStripe;

    switch (type) {
    case PARTICLE_BILLBOARD:
        return &billboard;
    case PARTICLE_DIRECTIONAL:
        return &directional;
    case PARTICLE_FREE:
        return &free;
    case PARTICLE_LINE:
        return &line;
    case PARTICLE_POINT:
        return &point;
    case PARTICLE_STRIPE:
        return &stripe;
    case PARTICLE_SMOOTH_STRIPE:
        return &smoothStripe;
    default:
        return &billboard;
    }
}

} // namespace ef
} // namespace nw4r
