#include "game/game.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <set>

namespace {
constexpr const char* KEYBOARD = "org/lwjgl/input/Keyboard";
constexpr const char* BUFFER = "java/nio/Buffer";
constexpr const char* ENUM = "java/lang/Enum";
constexpr const char* LIST = "java/util/ArrayList";
constexpr const char* HASH_MAP = "java/util/HashMap";
constexpr const char* HASH_NODE = "java/util/HashMap$Node";
constexpr const char* INTEGER = "java/lang/Integer";
constexpr const char* FLOAT = "java/lang/Float";
constexpr const char* UNIQUE_ID = "java/util/UUID";
constexpr const char* STRING = "java/lang/String";
constexpr const char* PROFILE = "com/mojang/authlib/GameProfile";
constexpr const char* BLOCK_POS = "net/minecraft/util/BlockPos";
constexpr double EYE_HEIGHT = 1.62;

struct Brand {
    const char* prefix;
    const char* name;
};

// Earlier entries win. Lunar ships Forge classes too
constexpr Brand BRANDS[] = {
    {"com/moonsworth/lunar/", "Lunar Client"},
    {"net/badlion/", "Badlion Client"},
    {"net/labymod/", "LabyMod"},
    {"net/minecraftforge/common/ForgeVersion", "Forge"},
};

constexpr FieldId CORE[] = {
    FieldId::Instance, FieldId::Settings, FieldId::LocalPlayer, FieldId::Screen, FieldId::Fps,
    FieldId::AttackKey, FieldId::Pressed, FieldId::X, FieldId::Y, FieldId::Z, FieldId::Yaw,
};

constexpr std::size_t index(ClassId id) {
    return static_cast<std::size_t>(id);
}

constexpr std::size_t index(FieldId id) {
    return static_cast<std::size_t>(id);
}

const char* defaultBrand(Naming naming) {
    switch (naming) {
        case Naming::Mcp:
            return "MCP";
        case Naming::Calamus189:
            return "OneClient / Ornithe";
        default:
            return "Vanilla";
    }
}

bool usesLwjgl(const Process& process) {
    return std::ranges::any_of(LWJGL_LIBRARIES, [&](const char* library) {
        return process.module(library).has_value();
    });
}
}

bool Game::candidate(int pid) {
    auto process = Process::open(pid);
    return process && usesLwjgl(*process);
}

Game::Result Game::attach(int pid, std::unique_ptr<Game>& out) {
    auto process = Process::open(pid);
    if (Process::denied(pid)) return Result::NoPermission;
    if (!process || !process->module(JVM_LIBRARY) || !usesLwjgl(*process)) return Result::NotReady;
    if (!process->readable()) return Result::NoPermission;
    std::unique_ptr<Game> game(new Game(*process));
    if (!game->jvm.load()) return Result::Unsupported;
    Result result = game->bind();
    if (result == Result::Attached) out = std::move(game);
    return result;
}

Game::Classes Game::loadedClasses(std::size_t* brand) const {
    std::set<std::string, std::less<>> wanted{KEYBOARD, BUFFER, ENUM, LIST, HASH_MAP, HASH_NODE, INTEGER, FLOAT, UNIQUE_ID, STRING, PROFILE, BLOCK_POS};
    for (std::size_t i = 0; i < CLASS_COUNT; i++) {
        for (const char* className : classNames(static_cast<ClassId>(i))) {
            if (className) wanted.insert(className);
        }
    }
    Classes classes;
    jvm.forEachClass([&](const std::string& className, Address klass) {
        if (wanted.contains(className)) classes.emplace(className, klass);
        for (std::size_t i = 0; brand && i < *brand; i++) {
            if (className.starts_with(BRANDS[i].prefix)) *brand = i;
        }
    });
    return classes;
}

Game::Result Game::bind() {
    std::size_t brand = std::size(BRANDS);
    Classes classes = loadedClasses(&brand);
    bool recognized = false;
    for (std::size_t i = 0; i < static_cast<std::size_t>(Naming::Count); i++) {
        auto candidate = static_cast<Naming>(i);
        // Several class loaders may hold the same class, so find the one in use
        auto [begin, end] = classes.equal_range(classNames(ClassId::Minecraft)[i]);
        for (auto found = begin; found != end; ++found) {
            if (!bindCore(candidate, found->second, classes)) continue;
            recognized = true;
            if (!keyBinding(FieldId::AttackKey)) continue;

            version = candidate == Naming::Official1710 ? "1.7.10" : "1.8.9";
            if (candidate == Naming::Mcp) {
                std::string type;
                for (const char* field : namesFor(fieldNames(FieldId::LocalPlayer), candidate)) {
                    if (type.empty()) type = jvm.fieldDescriptor(found->second, field);
                }
                if (type.ends_with("/EntityClientPlayerMP;")) {
                    version = "1.7.10";
                } else if (!classes.contains(BLOCK_POS)) {
                    return Result::Unsupported;
                }
            }
            bindKeyboard(classes);
            name = std::string(brand < std::size(BRANDS) ? BRANDS[brand].name : defaultBrand(naming)) + " " + version;
            return Result::Attached;
        }
    }
    return recognized ? Result::NotReady : Result::NotRecognized;
}

bool Game::bindCore(Naming candidate, Address minecraft, const Classes& classes) {
    naming = candidate;
    klasses.fill(0);
    offsets.fill(0);
    klasses[index(ClassId::Minecraft)] = minecraft;
    bindFields(classes);
    return std::all_of(std::begin(CORE), std::end(CORE), [&](FieldId field) {
        return offsets[index(field)] != 0;
    });
}

void Game::bindFields(const Classes& classes) {
    std::size_t column = static_cast<std::size_t>(naming);
    Address loader = jvm.loader(klasses[index(ClassId::Minecraft)]);
    for (std::size_t i = 0; i < CLASS_COUNT; i++) {
        if (klasses[i]) continue;
        const char* className = classNames(static_cast<ClassId>(i))[column];
        if (!className) continue;
        auto [begin, end] = classes.equal_range(className);
        for (auto found = begin; found != end; ++found) {
            if (!klasses[i] || jvm.loader(found->second) == loader) klasses[i] = found->second;
        }
    }
    for (std::size_t i = 0; i < FIELD_COUNT; i++) {
        const FieldNames& field = fieldNames(static_cast<FieldId>(i));
        Address owner = klasses[index(field.owner)];
        if (offsets[i] || !owner) continue;
        // Check the type as well to reject fields that share a name by chance
        std::string type(1, field.kind);
        if (field.type != ClassId::Count && classNames(field.type)[column]) type += std::string(classNames(field.type)[column]) + ";";
        for (const char* candidate : namesFor(field, naming)) {
            if (!offsets[i] && candidate) offsets[i] = jvm.fieldOffset(owner, candidate, type).value_or(0);
        }
    }
    bindLibrary(classes);
}

void Game::bindLibrary(const Classes& classes) {
    auto offset = [&](const char* owner, const char* field, const char* type) {
        auto found = classes.find(owner);
        return found == classes.end() ? 0 : jvm.fieldOffset(found->second, field, type).value_or(0);
    };
    bufferAddress = offset(BUFFER, "address", "J");
    enumOrdinal = offset(ENUM, "ordinal", "I");
    listElements = offset(LIST, "elementData", "[");
    listSize = offset(LIST, "size", "I");
    mapTable = offset(HASH_MAP, "table", "[");
    nodeKey = offset(HASH_NODE, "key", "L");
    nodeNext = offset(HASH_NODE, "next", "L");
    nodeValue = offset(HASH_NODE, "value", "L");
    integerValue = offset(INTEGER, "value", "I");
    floatValue = offset(FLOAT, "value", "F");
    idHigh = offset(UNIQUE_ID, "mostSigBits", "J");
    idLow = offset(UNIQUE_ID, "leastSigBits", "J");
    stringValue = offset(STRING, "value", "[");
    stringCoder = offset(STRING, "coder", "B");
    profileName = offset(PROFILE, "name", "L");
    auto list = classes.find(LIST);
    listClass = list == classes.end() ? 0 : list->second;
}

void Game::bindKeyboard(const Classes& classes) {
    auto [begin, end] = classes.equal_range(KEYBOARD);
    for (auto found = begin; bufferAddress && found != end; ++found) {
        auto keys = jvm.fieldOffset(found->second, "keyDownBuffer", "Ljava/nio/ByteBuffer;");
        if (!keys || !jvm.reference(jvm.mirror(found->second) + *keys)) continue;
        keyboardClass = found->second;
        keyBuffer = *keys;
        return;
    }
}

bool Game::complete() const {
    auto column = static_cast<std::size_t>(legacy() ? Naming::Official1710 : Naming::Official189);
    for (std::size_t i = 0; i < CLASS_COUNT; i++) {
        if (!klasses[i] && classNames(static_cast<ClassId>(i))[column]) return false;
    }
    return true;
}

void Game::bindRemaining() {
    bindFields(loadedClasses());
}

Address Game::at(Address object, FieldId field) const {
    std::uint32_t offset = offsets[index(field)];
    return object && offset ? object + offset : 0;
}

Address Game::follow(Address object, FieldId field) const {
    Address address = at(object, field);
    return address ? jvm.reference(address) : 0;
}

bool Game::isA(Address object, ClassId type) const {
    Address klass = klasses[index(type)];
    return object && klass && jvm.instanceOf(object, klass);
}

Address Game::minecraft() const {
    Address object = follow(jvm.mirror(klasses[index(ClassId::Minecraft)]), FieldId::Instance);
    return isA(object, ClassId::Minecraft) ? object : 0;
}

Address Game::player() const {
    Address object = follow(minecraft(), FieldId::LocalPlayer);
    return isA(object, ClassId::Entity) ? object : 0;
}

Address Game::keyBinding(FieldId key) const {
    Address settings = follow(minecraft(), FieldId::Settings);
    Address binding = isA(settings, ClassId::GameSettings) ? follow(settings, key) : 0;
    return isA(binding, ClassId::KeyBinding) ? binding : 0;
}

GameState Game::state() const {
    GameState state;
    state.fps = value<int>(jvm.mirror(klasses[index(ClassId::Minecraft)]), FieldId::Fps);
    Address client = minecraft();
    if (!client) return state;
    state.screenOpen = follow(client, FieldId::Screen) != 0;
    if (Address self = player()) {
        state.x = value<double>(self, FieldId::X, NAN);
        state.y = value<double>(self, FieldId::Y, NAN);
        state.z = value<double>(self, FieldId::Z, NAN);
        state.yaw = value<float>(self, FieldId::Yaw, NAN);
        // Discard values read in the middle of a GC
        state.inWorld = std::isfinite(state.x) && std::isfinite(state.y) && std::isfinite(state.z) && std::isfinite(state.yaw) && std::abs(state.x) < 3.2e7 && std::abs(state.z) < 3.2e7;
    }
    if (!readsKeys()) return state;
    Address buffer = jvm.reference(jvm.mirror(keyboardClass) + keyBuffer);
    Address keys = buffer ? process.pointer(buffer + bufferAddress) : 0;
    if (!keys || !process.read(keys, state.keys.data(), state.keys.size())) state.keys.fill(0);
    return state;
}

bool Game::playing() const {
    Address client = minecraft();
    return client && player() && !follow(client, FieldId::Screen) && value<std::uint8_t>(client, FieldId::Focused);
}

bool Game::held(FieldId key) const {
    return value<std::uint8_t>(keyBinding(key), FieldId::Pressed) != 0;
}

std::optional<double> Game::mouseStep() const {
    float sensitivity = value<float>(follow(minecraft(), FieldId::Settings), FieldId::Sensitivity, NAN);
    if (!std::isfinite(sensitivity)) return std::nullopt;
    // The formula the game applies to mouse input
    float scale = sensitivity * 0.6F + 0.2F;
    return scale * scale * scale * 8.0F * 0.15;
}

bool Game::lookingAtBlock() const {
    // MovingObjectType is ordered MISS, BLOCK, ENTITY
    Address type = follow(follow(minecraft(), FieldId::Hit), FieldId::HitType);
    return type && enumOrdinal && process.read<int>(type + enumOrdinal) == 1;
}

bool Game::breakingBlock() const {
    return value<std::uint8_t>(follow(minecraft(), FieldId::Controller), FieldId::Breaking) != 0;
}

Address Game::mainStack(int slot) const {
    return jvm.element(follow(follow(player(), FieldId::PlayerInventory), FieldId::MainItems), slot);
}

int Game::selectedSlot() const {
    int slot = value<int>(follow(player(), FieldId::PlayerInventory), FieldId::SelectedSlot, -1);
    return slot >= 0 && slot < 9 ? slot : -1;
}

HeldItem Game::heldItem() const {
    Address item = follow(mainStack(selectedSlot()), FieldId::StackItem);
    if (!item) return HeldItem::None;

    constexpr std::pair<ClassId, HeldItem> TYPES[] = {
        {ClassId::BlockItem, HeldItem::Block},
        {ClassId::FoodItem, HeldItem::Food},
        {ClassId::FishingRodItem, HeldItem::FishingRod},
        {ClassId::EnderPearlItem, HeldItem::EnderPearl},
        {ClassId::SnowballItem, HeldItem::Throwable},
        {ClassId::EggItem, HeldItem::Throwable},
        {ClassId::FireChargeItem, HeldItem::Throwable},
    };
    for (const auto& [type, held] : TYPES) {
        if (isA(item, type)) return held;
    }
    return HeldItem::Other;
}

std::optional<View> Game::view() const {
    Address self = player();
    std::array<double, 2> x, z;
    Address bounds = follow(self, FieldId::Bounds);
    // posY of the own player is at eye level on 1.7.10, so use the bounding box on both versions
    double feet = value<double>(bounds, FieldId::MinY, NAN);
    x = {value<double>(bounds, FieldId::MinX, NAN), value<double>(bounds, FieldId::MaxX, NAN)};
    z = {value<double>(bounds, FieldId::MinZ, NAN), value<double>(bounds, FieldId::MaxZ, NAN)};
    View view{{(x[0] + x[1]) / 2, feet + EYE_HEIGHT, (z[0] + z[1]) / 2}, value<float>(self, FieldId::Yaw, NAN), value<float>(self, FieldId::Pitch, NAN)};
    bool valid = std::isfinite(view.eye.x) && std::isfinite(view.eye.y) && std::isfinite(view.eye.z) && std::isfinite(view.yaw) && std::isfinite(view.pitch);
    return valid ? std::optional(view) : std::nullopt;
}

Game::Kind Game::kindOf(Address entity) {
    Address klass = jvm.klassOf(entity);
    auto known = kinds.find(klass);
    if (known != kinds.end()) return known->second;
    if (!isA(entity, ClassId::Entity)) return Kind::Other;
    Kind kind = isA(entity, ClassId::Player) ? Kind::Player : isA(entity, ClassId::Mob) ? Kind::Mob : Kind::Other;
    kinds.emplace(klass, kind);
    return kind;
}

std::vector<Address> Game::listItems(Address list, int limit) const {
    std::vector<Address> result;
    if (!list || !listClass || !listElements || !listSize || !jvm.instanceOf(list, listClass)) return result;
    Address elements = jvm.reference(list + listElements);
    int count = std::min(process.read<int>(list + listSize).value_or(0), limit);
    for (int i = 0; i < count; i++) {
        if (Address item = jvm.element(elements, i)) result.push_back(item);
    }
    return result;
}

std::string Game::string(Address object) const {
    Address value = object && stringValue ? jvm.reference(object + stringValue) : 0;
    int length = std::clamp(jvm.arrayLength(value), 0, 256);
    // Java 9 and later store Latin-1 text as bytes
    bool wide = !stringCoder || process.read<std::uint8_t>(object + stringCoder).value_or(0) == 1;
    std::string bytes(length * (stringCoder ? 1 : 2), '\0');
    if (bytes.empty() || !process.read(jvm.arrayData(value, stringCoder ? 1 : 2), bytes.data(), bytes.size())) return {};
    if (!wide) return bytes;
    std::string text;
    for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
        unsigned code = static_cast<std::uint8_t>(bytes[i]) | static_cast<std::uint8_t>(bytes[i + 1]) << 8;
        text += code < 0x80 ? static_cast<char>(code) : code == 0xa7 ? '\xa7' : '?';
    }
    return text;
}

Game::UniqueId Game::uniqueId(Address object) const {
    if (!object || !idHigh || !idLow) return {};
    return {process.read<std::uint64_t>(object + idHigh).value_or(0), process.read<std::uint64_t>(object + idLow).value_or(0)};
}

const Game::Identity& Game::identity(Address player, int id) {
    auto now = std::chrono::steady_clock::now();
    if (identities.size() > 1000) identities.clear();
    Identity& known = identities[id];
    if (now < known.expires) return known;
    Address profile = follow(player, FieldId::Profile);
    known.name = profile && profileName ? string(jvm.reference(profile + profileName)) : std::string();
    known.id = uniqueId(follow(player, FieldId::UniqueId));
    known.expires = now + std::chrono::seconds(1);
    return known;
}

void Game::updateTabList() {
    auto now = std::chrono::steady_clock::now();
    if (now < nextTabUpdate || jvm.collecting()) return;
    nextTabUpdate = now + std::chrono::milliseconds(500);
    tabIds.clear();
    tabNames.clear();
    Address connection = follow(follow(minecraft(), FieldId::Controller), FieldId::Connection);
    if (legacy()) {
        for (Address info : listItems(follow(connection, FieldId::PlayerInfoList), 1000)) {
            std::string raw = string(follow(info, FieldId::PlayerInfoName));
            std::string plain;
            for (std::size_t i = 0; i < raw.size(); i++) {
                if (raw[i] == '\xa7') {
                    i++;
                } else {
                    plain += raw[i];
                }
            }
            tabNames.push_back(plain);
        }
        return;
    }
    forEachEntry(follow(connection, FieldId::PlayerInfoMap), [&](Address node) {
        tabIds.insert(uniqueId(jvm.reference(node + nodeKey)));
    });
}

void Game::forEachEntry(Address map, const std::function<void(Address)>& action) const {
    if (!map || !mapTable || !nodeKey || !nodeNext || !nodeValue) return;
    Address table = jvm.reference(map + mapTable);
    int buckets = std::min(jvm.arrayLength(table), 8192);
    for (int i = 0; i < buckets; i++) {
        Address node = jvm.element(table, i);
        for (int depth = 0; node && depth < 64; depth++) {
            action(node);
            node = jvm.reference(node + nodeNext);
        }
    }
}

float Game::health(Address entity) const {
    constexpr int HEALTH_ID = 6;
    float health = 0;
    forEachEntry(follow(follow(entity, FieldId::WatchedData), FieldId::WatchedMap), [&](Address node) {
        Address key = jvm.reference(node + nodeKey);
        if (!key || process.read<int>(key + integerValue) != HEALTH_ID) return;
        Address boxed = follow(jvm.reference(node + nodeValue), FieldId::WatchedObject);
        float read = boxed && floatValue ? process.read<float>(boxed + floatValue).value_or(0) : 0;
        if (std::isfinite(read)) health = read;
    });
    return health;
}

bool Game::inTabList(const Identity& identity) const {
    if (!legacy()) return tabIds.contains(identity.id);
    return std::any_of(tabNames.begin(), tabNames.end(), [&](const std::string& entry) {
        // Formatting codes can push the end of a name past the 16 character limit of 1.7.10
        return entry == identity.name || (entry.size() >= 8 && identity.name.starts_with(entry));
    });
}

bool Game::isBot(const Identity& identity, const BotFilter& filter) const {
    if (identity.name.empty()) return false;
    if (filter.names) {
        std::string_view name = identity.name;
        if (name.starts_with('.')) name.remove_prefix(1);
        bool valid = name.size() >= 2 && name.size() <= 16 && std::all_of(name.begin(), name.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '_';
        });
        if (!valid) return true;
    }
    return filter.tabList && !inTabList(identity);
}

std::vector<Target> Game::targets(const TargetQuery& query) {
    std::vector<Target> result;
    Address self = player();
    if (!self) return result;
    BotFilter filter = query.bots;
    if (filter.tabList) {
        updateTabList();
        // A list without the own player was read incompletely or is hidden by the server
        filter.tabList = inTabList(identity(self, value<int>(self, FieldId::Id)));
    }
    for (Address entity : listItems(follow(follow(minecraft(), FieldId::Level), FieldId::Entities), 2000)) {
        if (entity == self) continue;
        Kind kind = kindOf(entity);
        if (kind != Kind::Player && !(query.mobs && kind == Kind::Mob)) continue;
        if (value<std::uint8_t>(entity, FieldId::Removed, 1) || value<int>(entity, FieldId::DeathTime, 1) > 0) continue;
        Address bounds = follow(entity, FieldId::Bounds);
        Target target{
            value<int>(entity, FieldId::Id),
            {value<double>(bounds, FieldId::MinX, NAN), value<double>(bounds, FieldId::MinY, NAN), value<double>(bounds, FieldId::MinZ, NAN)},
            {value<double>(bounds, FieldId::MaxX, NAN), value<double>(bounds, FieldId::MaxY, NAN), value<double>(bounds, FieldId::MaxZ, NAN)},
            motion(entity),
            {},
            query.health ? health(entity) : 0,
        };
        if (!(target.minimum.x <= target.maximum.x && target.minimum.y <= target.maximum.y && target.minimum.z <= target.maximum.z)) continue;
        if (kind == Kind::Player) {
            const Identity& known = identity(entity, target.id);
            if (isBot(known, filter)) continue;
            target.name = known.name;
        }
        result.push_back(std::move(target));
    }
    return result;
}

Vector Game::motion(Address entity) const {
    Vector motion{
        value<double>(entity, FieldId::X) - value<double>(entity, FieldId::LastX),
        value<double>(entity, FieldId::Y) - value<double>(entity, FieldId::LastY),
        value<double>(entity, FieldId::Z) - value<double>(entity, FieldId::LastZ),
    };
    bool finite = std::isfinite(motion.x) && std::isfinite(motion.y) && std::isfinite(motion.z);
    return finite ? motion : Vector{};
}

std::optional<Camera> Game::camera() const {
    Address mirror = jvm.mirror(klasses[index(ClassId::CameraInfo)]);
    Address modelView = follow(mirror, legacy() ? FieldId::LegacyModelView : FieldId::ModelView);
    Address projection = follow(mirror, legacy() ? FieldId::LegacyProjection : FieldId::Projection);
    Address self = player();
    if (!modelView || !projection || !self || !bufferAddress) return std::nullopt;
    Camera camera{};
    Address modelViewData = process.pointer(modelView + bufferAddress);
    Address projectionData = process.pointer(projection + bufferAddress);
    if (!modelViewData || !process.read(modelViewData, camera.modelView.data(), sizeof(camera.modelView))) return std::nullopt;
    if (!projectionData || !process.read(projectionData, camera.projection.data(), sizeof(camera.projection))) return std::nullopt;

    camera.partialTicks = std::clamp(value<float>(follow(minecraft(), FieldId::FrameTimer), FieldId::PartialTicks, 1), 0.0F, 1.0F);
    double behind = 1 - camera.partialTicks;
    Vector step = motion(self);
    camera.origin = {
        value<double>(self, FieldId::X, NAN) - step.x * behind,
        value<double>(self, FieldId::Y, NAN) - step.y * behind,
        value<double>(self, FieldId::Z, NAN) - step.z * behind,
    };
    bool finite = std::isfinite(camera.origin.x) && std::isfinite(camera.origin.y) && std::isfinite(camera.origin.z);
    return finite ? std::optional(camera) : std::nullopt;
}

std::optional<BlockPosition> Game::hitBlock() const {
    if (!lookingAtBlock()) return std::nullopt;
    Address hit = follow(minecraft(), FieldId::Hit);
    Address owner = legacy() ? hit : follow(hit, FieldId::HitPosition);
    auto x = process.read<int>(at(owner, legacy() ? FieldId::HitX : FieldId::PositionX));
    auto y = process.read<int>(at(owner, legacy() ? FieldId::HitY : FieldId::PositionY));
    auto z = process.read<int>(at(owner, legacy() ? FieldId::HitZ : FieldId::PositionZ));
    if (!x || !y || !z || *y < 0 || *y > 255) return std::nullopt;
    return BlockPosition{*x, *y, *z};
}

Address Game::blockAt(const BlockPosition& position) const {
    Address provider = follow(follow(minecraft(), FieldId::Level), FieldId::Chunks);
    if (!isA(provider, ClassId::ChunkProvider)) return 0;
    Address section = 0;
    for (Address chunk : listItems(follow(provider, FieldId::ChunkList), 5000)) {
        if (value<int>(chunk, FieldId::ChunkX) != position.x >> 4 || value<int>(chunk, FieldId::ChunkZ) != position.z >> 4) continue;
        section = jvm.element(follow(chunk, FieldId::Sections), position.y >> 4);
        break;
    }
    if (!section) return 0;

    int cell = (position.y & 15) << 8 | (position.z & 15) << 4 | (position.x & 15);
    if (!legacy()) {
        Address states = follow(section, FieldId::SectionStates);
        auto id = states ? process.read<std::uint16_t>(jvm.arrayData(states, 2) + cell * 2) : std::nullopt;
        Address list = follow(follow(jvm.mirror(klasses[index(ClassId::Block)]), FieldId::StateIds), FieldId::IdList);
        Address state = id && list ? jvm.element(jvm.reference(list + listElements), *id) : 0;
        return isA(state, ClassId::BlockState) ? follow(state, FieldId::StateBlock) : 0;
    }

    // 1.7.10 splits ids into 8 low bits and an optional array of 4 high bits
    Address low = follow(section, FieldId::SectionIds);
    auto id = low ? process.read<std::uint8_t>(jvm.arrayData(low, 1) + cell) : std::nullopt;
    if (!id) return 0;
    int blockId = *id;
    if (Address high = follow(follow(section, FieldId::SectionHighIds), FieldId::NibbleData)) {
        int pair = process.read<std::uint8_t>(jvm.arrayData(high, 1) + cell / 2).value_or(0);
        blockId |= (cell % 2 ? pair >> 4 : pair & 15) << 8;
    }
    Address registry = follow(jvm.mirror(klasses[index(ClassId::Block)]), FieldId::BlockRegistry);
    Address list = follow(follow(registry, FieldId::RegistryIds), FieldId::IdList);
    return list ? jvm.element(jvm.reference(list + listElements), blockId) : 0;
}

std::optional<BlockType> Game::blockType(const BlockPosition& position) const {
    constexpr std::pair<FieldId, BlockType> TYPES[] = {
        {FieldId::Rock, BlockType::Stone},
        {FieldId::Iron, BlockType::Stone},
        {FieldId::Anvil, BlockType::Stone},
        {FieldId::Ice, BlockType::Stone},
        {FieldId::PackedIce, BlockType::Stone},
        {FieldId::Wood, BlockType::Wood},
        {FieldId::Vine, BlockType::Wood},
        {FieldId::Gourd, BlockType::Wood},
        {FieldId::Grass, BlockType::Soil},
        {FieldId::Ground, BlockType::Soil},
        {FieldId::Sand, BlockType::Soil},
        {FieldId::Clay, BlockType::Soil},
        {FieldId::Snow, BlockType::Soil},
        {FieldId::CraftedSnow, BlockType::Soil},
        {FieldId::Leaves, BlockType::Leaves},
        {FieldId::Cloth, BlockType::Wool},
        {FieldId::Web, BlockType::Web},
    };
    Address block = blockAt(position);
    Address material = isA(block, ClassId::Block) ? follow(block, FieldId::BlockMaterial) : 0;
    if (!material) return std::nullopt;
    Address materials = jvm.mirror(klasses[index(ClassId::Material)]);
    for (const auto& [field, type] : TYPES) {
        if (follow(materials, field) == material) return type;
    }
    return BlockType::Other;
}

std::array<Tool, 9> Game::hotbar() const {
    constexpr std::pair<ClassId, ToolType> TYPES[] = {
        {ClassId::PickaxeItem, ToolType::Pickaxe},
        {ClassId::AxeItem, ToolType::Axe},
        {ClassId::ShovelItem, ToolType::Shovel},
        {ClassId::ShearsItem, ToolType::Shears},
        {ClassId::SwordItem, ToolType::Sword},
    };
    std::array<Tool, 9> tools{};
    for (int slot = 0; slot < 9; slot++) {
        Address item = follow(mainStack(slot), FieldId::StackItem);
        for (const auto& [type, tool] : TYPES) {
            if (!isA(item, type)) continue;
            tools[slot].type = tool;
            if (isA(item, ClassId::ToolItem)) tools[slot].speed = value<float>(item, FieldId::ToolSpeed, 1);
        }
    }
    return tools;
}

int Game::clickDelay() const {
    return value<int>(minecraft(), FieldId::ClickDelay);
}

bool Game::headLags() const {
    Address self = player();
    float yaw = value<float>(self, FieldId::Yaw);
    return value<float>(self, FieldId::HeadYaw, yaw) != yaw || value<float>(self, FieldId::PreviousHeadYaw, yaw) != yaw;
}

// Pausing the game for a write costs frames, so it keeps running. A GC that starts after the lookup needs longer
// than this limit to move an object and reuse its memory, so a fresh address is still good
bool Game::fresh(std::chrono::steady_clock::time_point lookup) const {
    return !jvm.collecting() && std::chrono::steady_clock::now() - lookup < std::chrono::milliseconds(1);
}

void Game::clearClickDelay() const {
    auto lookup = std::chrono::steady_clock::now();
    int delay = 0;
    Address address = at(minecraft(), FieldId::ClickDelay);
    if (address && fresh(lookup)) process.write(address, &delay, sizeof(delay));
}

float Game::AngleGrid::move(float current, int steps, double step) {
    constexpr double TOLERANCE = 0.001;
    double index = std::round((current - origin) / step);
    if (std::abs(origin + index * step - current) > TOLERANCE) {
        origin = current;
        index = 0;
    }
    return static_cast<float>(origin + (index + steps) * step);
}

void Game::turn(int yawSteps, int pitchSteps) {
    auto step = mouseStep();
    auto lookup = std::chrono::steady_clock::now();
    Address self = player();
    if (!at(self, FieldId::Yaw) || !at(self, FieldId::Pitch) || !fresh(lookup)) return;
    // Mouse input of the player between reading and writing would be lost, so keep these close together
    auto yaw = process.read<float>(at(self, FieldId::Yaw));
    auto pitch = process.read<float>(at(self, FieldId::Pitch));
    if (!step || !yaw || !pitch || !std::isfinite(*yaw) || !std::isfinite(*pitch)) return;
    float nextYaw = yawGrid.move(*yaw, yawSteps, *step);
    float nextPitch = std::clamp(pitchGrid.move(*pitch, pitchSteps, *step), -90.0F, 90.0F);
    process.write(at(self, FieldId::Yaw), &nextYaw, sizeof(nextYaw));
    process.write(at(self, FieldId::Pitch), &nextPitch, sizeof(nextPitch));
    // Move the previous angles too, as mouse input does, or the camera interpolation jumps
    add(at(self, FieldId::PreviousYaw), nextYaw - *yaw);
    add(at(self, FieldId::PreviousPitch), nextPitch - *pitch);
}

void Game::add(Address address, float amount) const {
    auto current = process.read<float>(address);
    if (!current || !std::isfinite(*current + amount)) return;
    float next = *current + amount;
    process.write(address, &next, sizeof(next));
}

void Game::syncHead() const {
    auto lookup = std::chrono::steady_clock::now();
    Address self = player();
    auto yaw = process.read<float>(at(self, FieldId::Yaw));
    if (!yaw || !at(self, FieldId::HeadYaw) || !at(self, FieldId::PreviousHeadYaw) || !fresh(lookup)) return;
    process.write(at(self, FieldId::HeadYaw), &*yaw, sizeof(float));
    process.write(at(self, FieldId::PreviousHeadYaw), &*yaw, sizeof(float));
}

void Game::selectSlot(int slot) const {
    auto lookup = std::chrono::steady_clock::now();
    Address address = at(follow(player(), FieldId::PlayerInventory), FieldId::SelectedSlot);
    if (address && slot >= 0 && slot < 9 && fresh(lookup)) process.write(address, &slot, sizeof(slot));
}
