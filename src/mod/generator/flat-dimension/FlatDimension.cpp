#include "FlatDimension.h"

#include "mod/generator/flat-dimension/FlatGenerator.h"

#include "mc/common/Brightness.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/DimensionConversionData.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/chunk/vanilla_level_chunk_upgrade/VanillaLevelChunkUpgrade.h"
#include "mc/world/level/dimension/DimensionArguments.h"
#include "mc/world/level/dimension/IClientDimensionExtensions.h"
#include "mc/world/level/dimension/OverworldBrightnessRamp.h"
#include "mc/world/level/dimension/VanillaDimensions.h"
#include "mc/world/level/levelgen/structure/StructureFeatureRegistry.h"
#include "mc/world/level/levelgen/structure/VillageFeature.h"
#include "mc/world/level/levelgen/v2/ChunkGeneratorStructureState.h"
#include "mc/world/level/storage/LevelData.h"

namespace flat_dimension {

FlatDimension::FlatDimension(
    std::string const&                           name,
    more_dimensions::DimensionFactoryInfo const& info
)
: Dimension(DimensionArguments(std::move(info.arguments), info.dimId, {-64, 320}, name)) {
    // 这里说明下，在DimensionFactoryInfo里面more-dimensions会提供维度id，请不要使用固定维度id，避免id冲突导致维度注册出现异常
    mDefaultBrightness->sky  = Brightness::MAX();
    mSeaLevel                = -61;
    mHasWeather              = true;
    mDimensionBrightnessRamp = std::make_unique<OverworldBrightnessRamp>();
    mDimensionBrightnessRamp->buildBrightnessRamp();

    // 从info.data中读取自定义方块类型
    mSurfaceBlock = info.data["SurfaceBlock"];
    mBedrockBlock = info.data["BedrockBlock"];
}

CompoundTag FlatDimension::generateNewData(std::string const& surfaceBlock, std::string const& bedrockBlock) {
    CompoundTag result;
    result["SurfaceBlock"] = surfaceBlock;
    result["BedrockBlock"] = bedrockBlock;
    return result;
}

std::unique_ptr<WorldGenerator>
FlatDimension::createGenerator(br::worldgen::StructureSetRegistry const& structureSetRegistry) {
    uint  seed      = 2024;
    auto& levelData = mLevel.getLevelData();

    // 实例化我们写的Generator类，传递方块类型参数
    std::unique_ptr<WorldGenerator> worldGenerator = std::make_unique<flat_generator::FlatGenerator>(
        *this,
        seed,
        levelData.mFlatWorldOptions,
        mSurfaceBlock,
        mBedrockBlock
    );

    // 此为必须，一些结构生成相关
    worldGenerator->mStructureFeatureRegistry->mGeneratorState =
        br::worldgen::ChunkGeneratorStructureState::createFlat(seed, worldGenerator->getBiomeSource(), {});

    return std::move(worldGenerator);
}

void FlatDimension::upgradeLevelChunk(ChunkSource& cs, LevelChunk& lc, LevelChunk& generatedChunk) {
    auto blockSource = BlockSource(static_cast<Level&>(mLevel), *this, cs, false, true, false);
    VanillaLevelChunkUpgrade::_upgradeLevelChunkViaMetaData(lc, generatedChunk, blockSource);
    VanillaLevelChunkUpgrade::_upgradeLevelChunkLegacy(lc, blockSource);
}

void FlatDimension::fixWallChunk(ChunkSource& cs, LevelChunk& lc) {
    auto blockSource = BlockSource(static_cast<Level&>(mLevel), *this, cs, false, true, false);
    VanillaLevelChunkUpgrade::fixWallChunk(lc, blockSource);
}

bool FlatDimension::levelChunkNeedsUpgrade(LevelChunk const& lc) const {
    return VanillaLevelChunkUpgrade::levelChunkNeedsUpgrade(lc);
}
void FlatDimension::_upgradeOldLimboEntity(CompoundTag& tag, ::LimboEntitiesVersion vers) {
    auto isTemplate = mLevel.getLevelData().mIsFromLockedTemplate;
    return VanillaLevelChunkUpgrade::upgradeOldLimboEntity(tag, vers, isTemplate);
}

std::unique_ptr<ChunkSource>
FlatDimension::_wrapStorageForVersionCompatibility(std::unique_ptr<ChunkSource> cs, ::StorageVersion /*ver*/) {
    return cs;
}

Vec3 FlatDimension::translatePosAcrossDimension(Vec3 const& fromPos, DimensionType fromId) const {
    Vec3 topos;
    VanillaDimensions::convertPointBetweenDimensions(fromPos, topos, fromId, mId, mLevel.getDimensionConversionData());
    constexpr auto clampVal = 32000000.0f - 128.0f;

    topos.x = std::clamp(topos.x, -clampVal, clampVal);
    topos.z = std::clamp(topos.z, -clampVal, clampVal);

    return topos;
}

short FlatDimension::getCloudHeight() const { return 192; }

// bool FlatDimension::hasPrecipitationFog() const { return true; }

} // namespace flat_dimension