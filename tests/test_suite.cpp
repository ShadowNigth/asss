#include "cs15/bsp_loader.hpp"
#include "cs15/game.hpp"
#include "cs15/jpeg_encoder.hpp"
#include "cs15/mdl_loader.hpp"
#include "cs15/network.hpp"
#include "cs15/pak_loader.hpp"
#include "cs15/renderer.hpp"
#include "cs15/wad_loader.hpp"

#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

using namespace cs15;

static int gPassed = 0;

#define CHECK(cond, msg)                                                           \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << "[FAIL] " << msg << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            return 1;                                                              \
        }                                                                          \
        gPassed++;                                                                 \
    } while (0)

static int testMathAndCamera() {
    auto b0 = anglesToBasis(0.0f, 0.0f);
    CHECK(std::fabs(b0.forward.x - 1.0f) < 1e-4f, "yaw=0 forward is +X");
    CHECK(std::fabs(b0.right.y + 1.0f) < 1e-4f, "yaw=0 right is -Y");
    CHECK(std::fabs(b0.up.z - 1.0f) < 1e-4f, "yaw=0 up is +Z");

    AABB box{{-10, -10, -10}, {10, 10, 10}};
    float t = 0;
    Vec3 n;
    CHECK(box.intersectRay({-50, 0, 0}, {1, 0, 0}, 200.0f, t, n), "Ray hits AABB");
    CHECK(std::fabs(t - 40.0f) < 1e-3f && n.x < -0.5f, "Ray hit distance & normal match");
    return 0;
}

static int testWeaponsAndBuyMenu() {
    CHECK(getWeaponSpec(WeaponId::AK47).price == 2500, "AK-47 price is $2500");
    CHECK(getWeaponSpec(WeaponId::M4A1).price == 3100, "M4A1 price is $3100");
    CHECK(getWeaponSpec(WeaponId::AWP).price == 4750, "AWP price is $4750");
    CHECK(getWeaponSpec(WeaponId::M4A1).hasSilencer, "M4A1 has silencer");
    CHECK(getWeaponSpec(WeaponId::USP).hasSilencer, "USP has silencer");
    CHECK(getWeaponSpec(WeaponId::Glock18).hasBurst, "Glock18 has burst");
    CHECK(findWeaponByName("ak47") == WeaponId::AK47, "findWeaponByName ak47");
    CHECK(findWeaponByName("awp") == WeaponId::AWP, "findWeaponByName awp");

    auto ctRifles = getBuyCategoryItems(4, Team::CounterTerrorist);
    auto tRifles = getBuyCategoryItems(4, Team::Terrorist);
    CHECK(!ctRifles.empty() && !tRifles.empty(), "Rifle buy menus populated");

    bool ctHasM4 = false, ctHasAK = false;
    for (const auto& it : ctRifles) {
        if (it.weapon == WeaponId::M4A1) ctHasM4 = true;
        if (it.weapon == WeaponId::AK47) ctHasAK = true;
    }
    CHECK(ctHasM4 && !ctHasAK, "CT can buy M4A1 but not AK47");
    return 0;
}

static int testGoldSrcParsersSynthetic() {
    // 1. Synthetic WAD3 with 1 embedded 16x16 miptex
    {
        const uint32_t w = 16, h = 16;
        const size_t mip0 = w * h, mip1 = 64, mip2 = 16, mip3 = 4;
        const size_t mtSize = 40 + mip0 + mip1 + mip2 + mip3 + 2 + 256 * 3;
        std::vector<uint8_t> wad(12 + mtSize + 32, 0);
        std::memcpy(wad.data(), "WAD3", 4);
        uint32_t numLumps = 1, dirOff = uint32_t(12 + mtSize);
        std::memcpy(wad.data() + 4, &numLumps, 4);
        std::memcpy(wad.data() + 8, &dirOff, 4);

        uint8_t* mt = wad.data() + 12;
        std::memcpy(mt, "TEST_CRATE", 10);
        std::memcpy(mt + 16, &w, 4);
        std::memcpy(mt + 20, &h, 4);
        uint32_t o0 = 40, o1 = uint32_t(40 + mip0), o2 = uint32_t(o1 + mip1), o3 = uint32_t(o2 + mip2);
        std::memcpy(mt + 24, &o0, 4);
        std::memcpy(mt + 28, &o1, 4);
        std::memcpy(mt + 32, &o2, 4);
        std::memcpy(mt + 36, &o3, 4);
        std::memset(mt + o0, 7, mip0);
        uint16_t colors = 256;
        size_t palOff = o3 + mip3;
        std::memcpy(mt + palOff, &colors, 2);
        mt[palOff + 2 + 7 * 3 + 0] = 200;
        mt[palOff + 2 + 7 * 3 + 1] = 150;
        mt[palOff + 2 + 7 * 3 + 2] = 90;

        uint8_t* dir = wad.data() + dirOff;
        uint32_t fpos = 12, dsz = uint32_t(mtSize);
        std::memcpy(dir + 0, &fpos, 4);
        std::memcpy(dir + 4, &dsz, 4);
        std::memcpy(dir + 8, &dsz, 4);
        dir[12] = 0x43;
        std::memcpy(dir + 16, "TEST_CRATE", 10);

        WadArchive archive;
        CHECK(archive.loadFromMemory(wad.data(), wad.size()), "Synthetic WAD3 loads");
        const Texture2D* tex = archive.findTexture("test_crate");
        CHECK(tex != nullptr && tex->width == 16 && tex->height == 16, "WAD3 texture decoded");
        CHECK(tex->pixels[0].r == 200 && tex->pixels[0].g == 150 && tex->pixels[0].b == 90, "WAD3 palette RGBA accurate");
    }

    // 2. Synthetic BSP v30 header + entity lump
    {
        std::string entStr = "{\n\"classname\" \"worldspawn\"\n}\n{\n\"classname\" \"info_player_start\"\n\"origin\" \"100 200 32\"\n\"angle\" \"90\"\n}\n";
        std::vector<uint8_t> bspBuf(4 + 15 * 8 + entStr.size(), 0);
        int32_t ver = 30;
        std::memcpy(bspBuf.data(), &ver, 4);
        int32_t entOff = 4 + 15 * 8;
        int32_t entLen = int32_t(entStr.size());
        std::memcpy(bspBuf.data() + 4, &entOff, 4);
        std::memcpy(bspBuf.data() + 8, &entLen, 4);
        std::memcpy(bspBuf.data() + entOff, entStr.data(), entStr.size());

        BspFile bsp;
        CHECK(bsp.loadFromMemory(bspBuf.data(), bspBuf.size()), "Synthetic BSP v30 loads");
        CHECK(bsp.entities.size() == 2, "BSP entity lump parsed 2 entities");
        CHECK(bsp.entities[1].get("classname") == "info_player_start", "BSP entity classname parsed");
        CHECK(std::fabs(bsp.entities[1].getOrigin().x - 100.0f) < 1e-3f, "BSP entity origin parsed");
    }

    // 3. Synthetic StudioMDL v10 header + 1 hitbox
    {
        std::vector<uint8_t> mdlBuf(244 + 32, 0);
        std::memcpy(mdlBuf.data(), "IDST", 4);
        int32_t ver = 10;
        std::memcpy(mdlBuf.data() + 4, &ver, 4);
        std::memcpy(mdlBuf.data() + 8, "models/player/urban/urban.mdl", 29);
        int32_t numHb = 1, hbIdx = 244;
        std::memcpy(mdlBuf.data() + 156, &numHb, 4);
        std::memcpy(mdlBuf.data() + 160, &hbIdx, 4);
        int32_t bone = 4, grp = 1;
        Vec3 mn{-6, -6, -6}, mx{6, 6, 6};
        std::memcpy(mdlBuf.data() + 244, &bone, 4);
        std::memcpy(mdlBuf.data() + 248, &grp, 4);
        std::memcpy(mdlBuf.data() + 252, &mn, 12);
        std::memcpy(mdlBuf.data() + 264, &mx, 12);

        MdlFile mdl;
        CHECK(mdl.loadFromMemory(mdlBuf.data(), mdlBuf.size()), "Synthetic StudioMDL v10 loads");
        CHECK(mdl.hitboxes.size() == 1 && mdl.hitboxes[0].group == 1, "StudioMDL hitbox parsed");
    }
    return 0;
}

static int testGameSimulationAndModes() {
    Game game;
    for (const auto& m : WorldMap::builtinMapNames()) {
        CHECK(game.loadMap(m), "Loaded built-in map " + m);
        CHECK(!game.map().triangles.empty(), "Map has render triangles: " + m);
        CHECK(!game.map().waypoints.empty(), "Map has bot waypoints: " + m);
    }

    // Test de_dust2 gameplay loop, buying, movement, shooting, bot AI
    CHECK(game.loadMap("de_dust2"), "Loaded de_dust2");
    Player& p = game.localPlayer();
    p.money = 16000;
    p.inBuyZone = true;
    CHECK(game.buyWeapon(p, WeaponId::M4A1), "Local CT bought M4A1");
    CHECK(game.buyEquipment(p, 2), "Local CT bought Kevlar+Helmet");
    CHECK(game.buyEquipment(p, 6), "Local CT bought Defusal Kit");
    CHECK(p.primary.id == WeaponId::M4A1 && p.armor == 100 && p.hasHelmet && p.hasDefuseKit, "Purchased items equipped");

    // Step through freeze time into live round and move forward
    InputState in;
    in.forward = true;
    Vec3 startPos = p.pos;
    for (int i = 0; i < 160; ++i) {
        in.fire = (i == 120);
        in.firePressed = (i == 120);
        game.update(0.03f, in);
    }
    CHECK(game.roundPhase() == RoundPhase::Live || game.roundPhase() == RoundPhase::RoundEnd, "Round transitioned past FreezeTime");
    CHECK(dist2D(startPos, p.pos) > 40.0f, "Player moved via GoldSrc PM_Move physics");
    CHECK(p.primary.clip < 30, "Weapon fired and consumed ammo");

    // Verify snapshot serialization
    auto snap = buildStateSnapshot(game);
    CHECK(snap.size() > 12 && snap[0] == 'C' && snap[1] == 'S' && snap[2] == '1' && snap[3] == '5', "Network snapshot valid");
    return 0;
}

static int testRendererAndJpeg() {
    Game game;
    game.loadMap("de_dust2");
    SoftwareRenderer ren(320, 180);
    ren.render(game);

    // Check framebuffer is non-blank
    uint64_t sum = 0;
    for (uint8_t b : ren.rgbBuffer()) sum += b;
    CHECK(sum > 100000, "Rendered 3D framebuffer has visible image data");

    std::vector<uint8_t> jpeg;
    CHECK(encodeJPEG(ren.rgbData(), ren.width(), ren.height(), 78, jpeg), "JPEG encoder succeeded");
    CHECK(jpeg.size() > 1000, "JPEG output has realistic compressed size");
    CHECK(jpeg[0] == 0xFF && jpeg[1] == 0xD8, "JPEG starts with SOI (FF D8)");
    CHECK(jpeg[jpeg.size() - 2] == 0xFF && jpeg[jpeg.size() - 1] == 0xD9, "JPEG ends with EOI (FF D9)");
    return 0;
}

static int testStudioMdlBoneMerge() {
    // Build synthetic parent agent skeleton + child weapon skeleton to test EF_BONEMERGE inheritance
    MdlFile agent;
    MdlBone root;
    root.name = "Bip01";
    root.parent = -1;
    root.value[0] = 0.0f; root.value[1] = 0.0f; root.value[2] = 30.0f;
    MdlBone hand;
    hand.name = "Bip01 R Hand";
    hand.parent = 0;
    hand.value[0] = 10.0f; hand.value[1] = -6.0f; hand.value[2] = 5.0f;
    agent.bones = {root, hand};

    std::vector<Mat3x4> agentBones;
    agent.computeBoneMatrices(-1, 0.0f, agentBones);
    CHECK(agentBones.size() == 2, "Agent skeleton evaluated 2 bones");
    Vec3 handWorld = agentBones[1].transformPoint({0, 0, 0});
    CHECK(std::fabs(handWorld.x - 10.0f) < 0.01f && std::fabs(handWorld.z - 35.0f) < 0.01f,
          "Agent R Hand bone accumulated parent offset");

    // Child p_*.mdl weapon with matched Bip01 R Hand + unmatched child barrel bone
    MdlFile weap;
    MdlBone wHand;
    wHand.name = "Bip01 R Hand";
    wHand.parent = -1;
    wHand.value[2] = 999.0f; // bogus bind offset that must be replaced by EF_BONEMERGE
    MdlBone barrel;
    barrel.name = "flash";
    barrel.parent = 0;
    barrel.value[0] = 12.0f; barrel.value[1] = 0.0f; barrel.value[2] = 2.0f;
    weap.bones = {wHand, barrel};

    std::vector<Mat3x4> weapBones;
    weap.computeBoneMatrices(-1, 0.0f, weapBones, &agent, &agentBones);
    Vec3 barrelWorld = weapBones[1].transformPoint({0, 0, 0});
    CHECK(std::fabs(barrelWorld.x - 22.0f) < 0.01f &&
          std::fabs(barrelWorld.y + 6.0f) < 0.01f &&
          std::fabs(barrelWorld.z - 37.0f) < 0.01f,
          "EF_BONEMERGE attaches unmatched weapon child bones to agent R Hand");
    return 0;
}

int main() {
    if (testMathAndCamera() != 0) return 1;
    if (testWeaponsAndBuyMenu() != 0) return 1;
    if (testGoldSrcParsersSynthetic() != 0) return 1;
    if (testStudioMdlBoneMerge() != 0) return 1;
    if (testGameSimulationAndModes() != 0) return 1;
    if (testRendererAndJpeg() != 0) return 1;

    std::cout << "ALL CS 1.5 C++17 TESTS PASSED (" << gPassed << " assertions)!\n";
    return 0;
}
