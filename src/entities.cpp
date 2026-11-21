#include "cs15/entities.hpp"

#include <cmath>

namespace cs15 {

void stepGrenadePhysics(GrenadeEntity& g, const WorldMap& map, float dt, float gravity) {
    if (!g.active) return;
    g.fuse -= dt;
    g.vel.z -= gravity * 0.65f * dt;

    Vec3 step = g.vel * dt;
    float dist = step.length();
    if (dist > 1e-4f) {
        Vec3 dir = step / dist;
        RayHit h = map.traceRay(g.pos, dir, dist + 6.0f);
        if (h.hit) {
            g.pos = h.point + h.normal * 5.0f;
            float vn = g.vel.dot(h.normal);
            g.vel = g.vel - h.normal * (1.55f * vn);
            // Ground friction
            if (h.normal.z > 0.5f) {
                g.vel.x *= 0.72f;
                g.vel.y *= 0.72f;
                if (std::fabs(g.vel.z) < 35.0f) g.vel.z = 0.0f;
            }
        } else {
            g.pos += step;
        }
    }
}

} // namespace cs15
