#pragma once

#include <array>
#include <cstddef>

// The order must match the tables in mapping.cpp
enum class ClassId : std::size_t {
    Minecraft,
    GameSettings,
    KeyBinding,
    PlayerController,
    ClientConnection,
    Timer,
    CameraInfo,
    HitResult,
    BoundingBox,
    World,
    ChunkProvider,
    Chunk,
    ChunkSection,
    Block,
    Material,
    IdMap,
    Entity,
    LivingEntity,
    Mob,
    Player,
    Inventory,
    ItemStack,
    BlockItem,
    FoodItem,
    FishingRodItem,
    EnderPearlItem,
    SnowballItem,
    EggItem,
    FireChargeItem,
    DataWatcher,
    WatchedValue,
    ToolItem,
    PickaxeItem,
    AxeItem,
    ShovelItem,
    ShearsItem,
    SwordItem,
    BlockPosition,
    BlockState,
    Registry,
    NibbleArray,
    PlayerInfo,
    Count,
};

enum class FieldId : std::size_t {
    Instance,
    Settings,
    LocalPlayer,
    Level,
    Screen,
    Focused,
    Fps,
    Controller,
    Hit,
    ClickDelay,
    FrameTimer,
    AttackKey,
    SneakKey,
    Sensitivity,
    Pressed,
    Breaking,
    Connection,
    PlayerInfoMap,
    PartialTicks,
    HitType,
    MinX,
    MinY,
    MinZ,
    MaxX,
    MaxY,
    MaxZ,
    Entities,
    Chunks,
    ChunkList,
    ChunkX,
    ChunkZ,
    Sections,
    IdList,
    BlockMaterial,
    Id,
    X,
    Y,
    Z,
    LastX,
    LastY,
    LastZ,
    Yaw,
    Pitch,
    PreviousYaw,
    PreviousPitch,
    Bounds,
    Removed,
    WatchedData,
    WatchedMap,
    WatchedObject,
    UniqueId,
    HeadYaw,
    PreviousHeadYaw,
    DeathTime,
    PlayerInventory,
    Profile,
    MainItems,
    SelectedSlot,
    StackItem,
    ToolSpeed,
    Rock,
    Iron,
    Anvil,
    Ice,
    PackedIce,
    Wood,
    Vine,
    Gourd,
    Grass,
    Ground,
    Sand,
    Clay,
    Snow,
    CraftedSnow,
    Leaves,
    Cloth,
    Web,
    ModelView,
    Projection,
    HitPosition,
    PositionX,
    PositionY,
    PositionZ,
    SectionStates,
    StateIds,
    StateBlock,
    LegacyModelView,
    LegacyProjection,
    HitX,
    HitY,
    HitZ,
    SectionIds,
    SectionHighIds,
    NibbleData,
    BlockRegistry,
    RegistryIds,
    PlayerInfoList,
    PlayerInfoName,
    Count,
};

enum class Naming : std::size_t {
    Mcp,
    Official189,
    Official1710,
    Calamus189,
    Count,
};

constexpr std::size_t CLASS_COUNT = static_cast<std::size_t>(ClassId::Count);
constexpr std::size_t FIELD_COUNT = static_cast<std::size_t>(FieldId::Count);

using ClassNames = std::array<const char*, static_cast<std::size_t>(Naming::Count)>;

struct FieldNames {
    ClassId owner;
    // First character of the JVM type descriptor
    char kind;
    ClassId type;
    const char* srg;
    const char* mcp;
    const char* official189;
    const char* official1710;
    const char* calamus189;
    // Where Lunar differs from MCP
    const char* lunar = nullptr;
};

const ClassNames& classNames(ClassId id);
const FieldNames& fieldNames(FieldId id);

std::array<const char*, 3> namesFor(const FieldNames& field, Naming naming);
