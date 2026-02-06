#include "FlatGenerator.h"

#include "mod/mc/FixedBiomeSource.h"
#include "mc/world/level/ChunkBlockPos.h"
#include "mc/world/level/block/BlockChangeContext.h"

#include "mc/deps/core/math/Random.h"
#include "mc/util/ThreadOwner.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ChunkPos.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/biome/Biome.h"
#include "mc/world/level/biome/registry/BiomeRegistry.h"
#include "mc/world/level/chunk/ChunkState.h"
#include "mc/world/level/chunk/ChunkViewSource.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/PostprocessingManager.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/levelgen/v1/ChunkLocalNoiseCache.h"
#include "mc/world/level/block/VanillaBlockTypeIds.h"
#include "mc/world/level/block/registry/BlockTypeRegistry.h"


namespace flat_generator {

FlatGenerator::FlatGenerator(
    Dimension& dimension, 
    uint seed, 
    Json::Value const& generationOptionsJSON,
    std::string const& surfaceBlock,
    std::string const& bedrockBlock
)
: FlatWorldGenerator(dimension, seed, generationOptionsJSON)
, mSurfaceBlock(surfaceBlock)
, mBedrockBlock(bedrockBlock)
{
    // 值得注意的是，我们是继承的FlatWorldGenerator，后续也会使用其内部成员，所以我们需要调用FlatWorldGenerator的构造
    random.mRandom->mObject.mSeed = seed;
    mSeed                         = seed;

    mBiome       = mLevel->getBiomeRegistry().lookupByName("minecraft:plains");
    mBiomeSource = std::make_unique<FixedBiomeSource>(*mBiome);
}

bool FlatGenerator::structurePostProcessChunk(ChunkViewSource& neighborhood) {
    ChunkPos chunkPos;
    chunkPos.x      = neighborhood.mArea->mBounds.mMin->x + 1;
    chunkPos.z      = neighborhood.mArea->mBounds.mMin->z + 1;
    auto levelChunk = neighborhood.getExistingChunk(chunkPos);

    auto seed = mSeed;

    // 必须，需要给区块上锁
    auto lockChunk = levelChunk->mDimension.mPostProcessingManager->tryLock(levelChunk->mPosition, neighborhood, {});

    if (!lockChunk.has_value()) {
        return false;
    }
    BlockSource blockSource(*mLevel, *neighborhood.mDimension, neighborhood, false, true, true);
    auto        chunkPosL         = levelChunk->mPosition;
    random.mRandom->mObject.mSeed = seed;
    auto one                      = 2 * (random.nextInt() / 2) + 1;
    auto two                      = 2 * (random.nextInt() / 2) + 1;
    random.mRandom->mObject.mSeed = seed ^ (chunkPosL->x * one + chunkPosL->z * two);

    WorldGenerator::addHardcodedSpawnAreas(*levelChunk);
    return true;
}

void FlatGenerator::loadChunk(LevelChunk& levelchunk, bool forceImmediateReplacementDataLoad) {
    auto chunkPos = levelchunk.mPosition;

    auto            blockPos = BlockPos(chunkPos->x, 0, chunkPos->z);
    DividedPos2d<4> dividedPos2D;
    dividedPos2D.x = (blockPos.x >> 31) - ((blockPos.x >> 31) - blockPos.x) / 4;
    dividedPos2D.z = (blockPos.z >> 31) - ((blockPos.z >> 31) - blockPos.z) / 4;

    // 这里并没有放置结构，只有单纯基本地形
    levelchunk.setBlockVolume(mPrototype, 0);

    // 直接设置方块：y=-64为基岩层，y=-63到y=0为表面层
    // 获取自定义方块
    auto& bedrockBlock = BlockTypeRegistry::get().getDefaultBlockState(HashedString(mBedrockBlock.c_str()));
    auto& surfaceBlock = BlockTypeRegistry::get().getDefaultBlockState(HashedString(mSurfaceBlock.c_str()));
    
    // 设置y=-64层为基岩
    int bedrockY = -64;
    for (int x = 0; x < 16; x++) {
        for (int z = 0; z < 16; z++) {
            BlockPos pos(x, bedrockY, z);
            levelchunk.setBlock(ChunkBlockPos(pos, -64), bedrockBlock, nullptr, nullptr, BlockChangeContext(false));
        }
    }
    
    // 设置y=-63到y=0层为表面方块
    for (int y = -63; y <= 0; y++) {
        for (int x = 0; x < 16; x++) {
            for (int z = 0; z < 16; z++) {
                BlockPos pos(x, y, z);
                levelchunk.setBlock(ChunkBlockPos(pos, -64), surfaceBlock, nullptr, nullptr, BlockChangeContext(false));
            }
        }
    }

    levelchunk.recomputeHeightMap(0);
    ChunkLocalNoiseCache chunkLocalNoiseCache(dividedPos2D, 8);
    mBiomeSource->fillBiomes(levelchunk, &chunkLocalNoiseCache);
    levelchunk.setSaved();
    auto loadState = ChunkState::Generating;
    levelchunk.mLoadState->compare_exchange_strong(loadState, ChunkState::Generated);
}

std::optional<short> FlatGenerator::getPreliminarySurfaceLevel(DividedPos2d<4> worldPos) const {
    // 超平坦的高度都是一样的，直接返回固定值即可
    // 由于我们从y=-63到y=0都是表面方块，表面在y=0
    return 0;
}

void FlatGenerator::prepareAndComputeHeights(
    BlockVolume&        box,
    ChunkPos const&     chunkPos,
    std::vector<short>& ZXheights,
    bool                factorInBeardsAndShavers,
    int                 skipTopN
) {
    auto heightMap = mPrototype->computeHeightMap();
    ZXheights.assign(heightMap->begin(), heightMap->end());
}

void FlatGenerator::prepareHeights(BlockVolume& box, ChunkPos const& chunkPos, bool factorInBeardsAndShavers) {
    // 在其它类型世界里，这里是需要对box进行处理，生成地形，超平坦没有这个需要，所以直接赋值即可
    box = mPrototype;
};

HashedString FlatGenerator::findStructureFeatureTypeAt(BlockPos const& blockPos) {
    return WorldGenerator::findStructureFeatureTypeAt(blockPos);
};

bool FlatGenerator::isStructureFeatureTypeAt(const BlockPos& blockPos, ::HashedString type) const {
    return WorldGenerator::isStructureFeatureTypeAt(blockPos, type);
}

bool FlatGenerator::findNearestStructureFeature(
    ::HashedString              type,
    BlockPos const&             blockPos,
    BlockPos&                   blockPos1,
    bool                        mustBeInNewChunks,
    std::optional<HashedString> hash
) {
    return WorldGenerator::findNearestStructureFeature(type, blockPos, blockPos1, mustBeInNewChunks, hash);
};

void FlatGenerator::garbageCollectBlueprints(buffer_span<ChunkPos> activeChunks) {
    return WorldGenerator::garbageCollectBlueprints(activeChunks);
};

} // namespace flat_generator