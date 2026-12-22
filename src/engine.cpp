#include "engine.hpp"
#include "module/anti_bot.hpp"
#include "module/esp.hpp"

#include <QDir>

#include <algorithm>
#include <cmath>

using namespace std::chrono_literals;

namespace {
Engine::GameInfo describe(const Game& game) {
    int pid = game.memory().pid();
    QString directory = QDir::fromNativeSeparators(QString::fromStdString(game.memory().directory()));
    if (directory.startsWith(QDir::homePath() + "/")) directory.replace(0, QDir::homePath().size(), "~");
    return {pid, QString::fromStdString(game.label()), directory};
}
}

Engine::Engine(int pid) : modules(createModules()), target(pid) {
    qRegisterMetaType<Engine::State>();
}

Engine::~Engine() {
    stop();
}

void Engine::start() {
    running = true;
    worker = std::thread(&Engine::run, this);
}

void Engine::stop() {
    running = false;
    if (worker.joinable()) worker.join();
}

OverlayFrame Engine::overlay() const {
    std::lock_guard lock(mutex);
    return frame;
}

void Engine::selectGame(int pid) {
    selected = pid;
}

void Engine::switchGame() {
    switching = true;
}

void Engine::run() {
    auto nextSearch = std::chrono::steady_clock::now();
    while (running) {
        if (game && switching.exchange(false)) {
            release();
            nextSearch = {};
        }
        if (game) {
            tick();
            std::this_thread::sleep_for(4ms);
            continue;
        }
        if (selected || std::chrono::steady_clock::now() >= nextSearch) {
            search();
            nextSearch = std::chrono::steady_clock::now() + 1s;
        }
        std::this_thread::sleep_for(50ms);
    }
    release();
}

void Engine::release() {
    std::lock_guard lock(mutex);
    if (game && game->memory().alive()) {
        Context context = createContext(game->state());
        for (auto& module : modules) {
            module->reset(context);
        }
    }
    game.reset();
    frame = {};
}

void Engine::search() {
    if (!Process::accessAllowed()) {
        report({Status::NoPermission, {}, false, false});
        return;
    }
    Status status = Status::Searching;
    std::erase_if(found, [](const auto& entry) {
        return !entry.second->memory().alive();
    });
    for (int pid : Process::findJava()) {
        if ((target && pid != target) || found.contains(pid)) continue;
        std::unique_ptr<Game> next;
        switch (Game::attach(pid, next)) {
            case Game::Result::Attached:
                found.emplace(pid, std::move(next));
                break;
            case Game::Result::NoPermission:
                status = Status::NoPermission;
                break;
            case Game::Result::NotRecognized:
                if (status != Status::NoPermission) status = Status::Waiting;
                break;
            case Game::Result::Unsupported:
                if (status != Status::NoPermission) status = Status::Unsupported;
                break;
            case Game::Result::NotReady:
                break;
        }
    }

    auto choice = found.find(selected.exchange(0));
    if (choice == found.end() && found.size() == 1) choice = found.begin();
    if (choice != found.end()) {
        attach(std::move(choice->second));
        found.clear();
        return;
    }
    if (found.empty()) {
        report({status, {}, false, false});
        return;
    }
    State state{Status::Choosing, {}, false, false};
    for (const auto& [pid, candidate] : found) {
        state.games.push_back(describe(*candidate));
    }
    report(state);
}

void Engine::attach(std::unique_ptr<Game> next) {
    std::lock_guard lock(mutex);
    game = std::move(next);
    previousKeys.fill(1);
    nextScan = {};
}

void Engine::tick() {
    std::lock_guard lock(mutex);
    if (!game->memory().alive()) {
        game.reset();
        frame = {};
        report({});
        return;
    }
    if (std::chrono::steady_clock::now() >= nextScan) {
        nextScan = std::chrono::steady_clock::now() + 3s;
        auto pids = target ? std::vector<int>{} : Process::findJava();
        bool others = std::any_of(pids.begin(), pids.end(), [&](int pid) {
            return pid != game->memory().pid() && Game::candidate(pid);
        });
        report({Status::Attached, {describe(*game)}, !game->legacy(), others});
    }

    GameState state = game->state();
    if (!game->readsKeys()) state.keys = tracker.keys(game->memory().pid());
    if (state.inWorld && !game->complete() && std::chrono::steady_clock::now() >= nextBind) {
        game->bindRemaining();
        nextBind = std::chrono::steady_clock::now() + 2s;
    }
    Context context = createContext(state);
    bool changed = false;
    for (auto& module : modules) {
        if (module->only189 && game->legacy()) continue;
        if (module->key && state.keys[module->key] && !previousKeys[module->key] && !state.screenOpen) {
            module->enabled = !module->enabled;
            changed = true;
        }
        if (module->enabled && (context.playing || (module->runsInScreens && state.inWorld))) {
            module->tick(context);
        } else {
            module->reset(context);
        }
    }
    if (!context.writes.empty()) {
        game->exclusive([&] {
            for (const auto& write : context.writes) {
                write();
            }
        });
    }
    previousKeys = state.keys;
    OverlayFrame next{0, createHud(state), std::move(context.esp), false};
    for (const auto& module : modules) {
        auto* hud = dynamic_cast<const Hud*>(module.get());
        if (hud) next.streamproof = hud->on("streamproof");
        if (module->enabled && (hud || dynamic_cast<const Esp*>(module.get()))) next.pid = game->memory().pid();
    }
    frame = std::move(next);
    if (changed) emit modulesChanged();
}

Context Engine::createContext(const GameState& state) {
    bool playing = state.inWorld && game->playing();
    Context context{*game, tracker, tracker.buttons(game->memory().pid()), playing, std::chrono::steady_clock::now(), {}, {}, {}};
    for (const auto& module : modules) {
        if (auto* antiBot = dynamic_cast<const AntiBot*>(module.get())) context.bots = antiBot->filter();
    }
    return context;
}

HudFrame Engine::createHud(const GameState& state) const {
    static constexpr const char* DIRECTIONS[] = {"S", "W", "N", "E"};
    const Hud* hud = nullptr;
    Hud::Content content;
    for (const auto& module : modules) {
        if (auto* found = dynamic_cast<const Hud*>(module.get())) {
            hud = found;
            continue;
        }
        if (!module->enabled || (module->only189 && game->legacy())) continue;
        std::string info = module->info();
        content.modules.push_back(info.empty() ? module->name : module->name + " " + info);
    }
    if (!hud || !hud->enabled) return {};
    content.fps = "FPS " + std::to_string(state.fps);
    if (state.inWorld) {
        int direction = static_cast<int>(std::floor(std::fmod(state.yaw, 360.0F) / 90 + 0.5F)) & 3;
        content.coordinates = QString("XYZ %1 %2 %3 %4").arg(state.x, 0, 'f', 1).arg(state.y, 0, 'f', 1).arg(state.z, 0, 'f', 1).arg(DIRECTIONS[direction]).toStdString();
    }
    return hud->frame(content);
}

void Engine::report(State state) {
    if (reported == state) return;
    reported = state;
    emit stateChanged(state);
}
