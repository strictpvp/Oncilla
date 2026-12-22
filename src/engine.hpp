#pragma once

#include "module/hud.hpp"
#include "module/modules.hpp"
#include "overlay/window_tracker.hpp"

#include <QObject>
#include <QList>
#include <QString>

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

struct OverlayFrame {
    int pid = 0;
    HudFrame hud;
    EspFrame esp;
    bool streamproof = false;

    bool operator==(const OverlayFrame&) const = default;
};

class Engine : public QObject {
    Q_OBJECT

public:
    enum class Status {
        Searching,
        Waiting,
        Choosing,
        Attached,
        Unsupported,
        NoPermission,
    };
    Q_ENUM(Status)

    struct GameInfo {
        int pid = 0;
        QString version;
        QString directory;

        bool operator==(const GameInfo&) const = default;
    };

    struct State {
        Status status = Status::Searching;
        QList<GameInfo> games;
        bool supports189 = false;
        bool canSwitch = false;

        bool operator==(const State&) const = default;
    };

    explicit Engine(int pid = 0);
    ~Engine() override;

    void start();
    void stop();

    template <typename Action>
    auto withModules(Action&& action) {
        std::lock_guard lock(mutex);
        return action(modules);
    }

    OverlayFrame overlay() const;
    void selectGame(int pid);
    void switchGame();

signals:
    void stateChanged(const Engine::State& state);
    void modulesChanged();

private:
    void run();
    void search();
    void tick();
    void attach(std::unique_ptr<Game> next);
    void release();
    void report(State state);
    Context createContext(const GameState& state);
    HudFrame createHud(const GameState& state) const;

    std::vector<std::unique_ptr<Module>> modules;
    mutable std::mutex mutex;
    std::thread worker;
    std::atomic<bool> running = false;

    const int target;
    std::atomic<int> selected = 0;
    std::atomic<bool> switching = false;
    std::unique_ptr<Game> game;
    std::map<int, std::unique_ptr<Game>> found;
    std::chrono::steady_clock::time_point nextScan{};
    std::chrono::steady_clock::time_point nextBind{};
    WindowTracker tracker;
    std::array<std::uint8_t, 256> previousKeys{};
    OverlayFrame frame;
    std::optional<State> reported;
};
