#pragma once

#include "core/hotspot.hpp"
#include "game/mapping.hpp"

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct GameState {
    bool inWorld = false;
    bool screenOpen = false;
    int fps = 0;
    double x = 0;
    double y = 0;
    double z = 0;
    float yaw = 0;
    std::array<std::uint8_t, 256> keys{};
};

struct Vector {
    double x, y, z;
};

struct View {
    Vector eye;
    float yaw;
    float pitch;
};

struct Target {
    int id;
    Vector minimum;
    Vector maximum;
    Vector motion;
    std::string name;
    float health;
};

struct BotFilter {
    bool tabList = false;
    bool names = false;
};

struct TargetQuery {
    BotFilter bots;
    bool mobs = false;
    bool health = false;
};

struct Camera {
    std::array<float, 16> modelView;
    std::array<float, 16> projection;
    // World position the matrices are relative to
    Vector origin;
    double partialTicks;
};

struct BlockPosition {
    int x, y, z;

    bool operator==(const BlockPosition&) const = default;
};

enum class BlockType {
    Other,
    Stone,
    Wood,
    Soil,
    Leaves,
    Wool,
    Web,
};

enum class ToolType {
    None,
    Pickaxe,
    Axe,
    Shovel,
    Shears,
    Sword,
};

struct Tool {
    ToolType type = ToolType::None;
    float speed = 1;
};

enum class HeldItem {
    None,
    Block,
    Food,
    FishingRod,
    EnderPearl,
    Throwable,
    Other,
};

class Game {
public:
    enum class Result {
        Attached,
        NotReady,
        NotRecognized,
        Unsupported,
        NoPermission,
    };

    static bool candidate(int pid);
    static Result attach(int pid, std::unique_ptr<Game>& out);

    const Process& memory() const {
        return process;
    }

    const std::string& label() const {
        return name;
    }

    bool legacy() const {
        return version == "1.7.10";
    }

    bool readsKeys() const {
        return keyboardClass != 0;
    }

    bool complete() const;
    void bindRemaining();

    GameState state() const;
    bool playing() const;
    bool held(FieldId key) const;
    // Degrees per mouse count at the current sensitivity
    std::optional<double> mouseStep() const;
    bool lookingAtBlock() const;
    bool breakingBlock() const;
    HeldItem heldItem() const;
    std::optional<View> view() const;
    std::vector<Target> targets(const TargetQuery& query);
    std::optional<Camera> camera() const;

    std::optional<BlockPosition> hitBlock() const;
    // Empty if the block could not be read
    std::optional<BlockType> blockType(const BlockPosition& position) const;
    std::array<Tool, 9> hotbar() const;
    int selectedSlot() const;

    int clickDelay() const;
    bool headLags() const;

    // Runs the action while the game is paused outside of a GC. Returns false without running it if that is not safe
    bool exclusive(const std::function<void()>& action) const;

    void clearClickDelay() const;
    void turn(int yawSteps, int pitchSteps);
    void syncHead() const;
    void selectSlot(int slot) const;

private:
    using Classes = std::multimap<std::string, Address>;

    enum class Kind {
        Player,
        Mob,
        Other,
    };

    explicit Game(const Process& target) : process(target), jvm(process) {
    }

    Result bind();
    Classes loadedClasses(std::size_t* brand = nullptr) const;
    bool bindCore(Naming candidate, Address minecraft, const Classes& classes);
    void bindFields(const Classes& classes);
    void bindLibrary(const Classes& classes);
    void bindKeyboard(const Classes& classes);

    Address minecraft() const;
    Address player() const;
    Address keyBinding(FieldId key) const;
    bool isA(Address object, ClassId type) const;
    Kind kindOf(Address entity);

    using UniqueId = std::pair<std::uint64_t, std::uint64_t>;

    struct Identity {
        std::string name;
        UniqueId id;
        std::chrono::steady_clock::time_point expires;
    };

    const Identity& identity(Address player, int id);
    UniqueId uniqueId(Address object) const;
    std::string string(Address object) const;
    Vector motion(Address entity) const;
    std::vector<Address> listItems(Address list, int limit) const;
    void forEachEntry(Address map, const std::function<void(Address node)>& action) const;
    float health(Address entity) const;
    // Angles reachable by whole mouse steps. Turning there and back ends on the exact same float
    struct AngleGrid {
        float move(float current, int steps, double step);

        double origin = 0;
    };

    void updateTabList();
    bool inTabList(const Identity& identity) const;
    bool isBot(const Identity& identity, const BotFilter& filter) const;
    Address blockAt(const BlockPosition& position) const;
    Address mainStack(int slot) const;

    void add(Address address, float amount) const;

    Address at(Address object, FieldId field) const;
    Address follow(Address object, FieldId field) const;

    template <typename T>
    T value(Address object, FieldId field, T fallback = {}) const {
        return process.read<T>(at(object, field)).value_or(fallback);
    }

    Process process;
    HotSpot jvm;
    std::string name;
    std::string version;
    Naming naming = Naming::Mcp;
    std::array<Address, CLASS_COUNT> klasses{};
    std::array<std::uint32_t, FIELD_COUNT> offsets{};
    std::map<Address, Kind> kinds;

    Address keyboardClass = 0;
    Address listClass = 0;
    std::uint32_t keyBuffer = 0;
    std::uint32_t bufferAddress = 0;
    std::uint32_t enumOrdinal = 0;
    std::uint32_t listElements = 0;
    std::uint32_t listSize = 0;
    std::uint32_t mapTable = 0;
    std::uint32_t nodeKey = 0;
    std::uint32_t nodeNext = 0;
    std::uint32_t nodeValue = 0;
    std::uint32_t integerValue = 0;
    std::uint32_t floatValue = 0;
    AngleGrid yawGrid;
    AngleGrid pitchGrid;
    std::uint32_t idHigh = 0;
    std::uint32_t idLow = 0;
    std::uint32_t stringValue = 0;
    std::uint32_t stringCoder = 0;
    std::uint32_t profileName = 0;

    std::map<int, Identity> identities;
    std::set<UniqueId> tabIds;
    std::vector<std::string> tabNames;
    std::chrono::steady_clock::time_point nextTabUpdate{};
};
