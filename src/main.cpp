#include "common/Logger.hpp"
#include "common/Config.hpp"
#include "network/UDPNetwork.hpp"
#include "network/SessionManager.hpp"
#include "game/Scene.hpp"
#include "game/GameEngine.hpp"
#include "game/Skill.hpp"
#include "game/Buff.hpp"
#include "core/ThreadPool.hpp"
#include "storage/FileStorage.hpp"
#include <iostream>
#include <csignal>
#include <atomic>
#include <thread>

std::atomic<bool> g_running{true};

void SignalHandler(int signal)
{
    LOG_INFO("Received signal ", signal, ", shutting down...");
    g_running = false;
}

void RegisterNetworkHandlers()
{
    auto& network = UDPNetwork::Instance();
    auto& gameEngine = GameEngine::Instance();

    network.RegisterHandler(PacketType::Login, 
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    network.RegisterHandler(PacketType::MoveStart,
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    network.RegisterHandler(PacketType::MoveStop,
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    network.RegisterHandler(PacketType::PositionUpdate,
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    network.RegisterHandler(PacketType::SkillCast,
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    network.RegisterHandler(PacketType::Disconnect,
        [&gameEngine](std::shared_ptr<Session> session, Packet& packet)
        {
            gameEngine.EnqueueNetworkMessage(session, std::move(packet));
        });

    LOG_INFO("Network handlers registered");
}

bool InitializeServer()
{
    LOG_INFO("Initializing MMO Server...");

    auto& config = Config::Instance();
    if (!config.Load("server.cfg"))
    {
        LOG_WARN("Config file not found, using defaults");
    }

    int portInt = 12345;
    int threadCount = 4;
    int logLevel = 1;

    config.GetInt("port", portInt);
    uint16_t port = static_cast<uint16_t>(portInt);
    config.GetInt("threads", threadCount);
    config.GetInt("log_level", logLevel);

    Logger::Instance().SetLogLevel(static_cast<LogLevel>(logLevel));

    SkillManager::Instance().InitializeDefaultSkills();
    BuffManager::Instance().InitializeDefaultBuffs();

    FileStorage::Instance().LoadAllPlayers();

    auto& threadPool = ThreadPool::Instance();
    threadPool.Start(static_cast<size_t>(threadCount));

    auto& network = UDPNetwork::Instance();
    if (!network.Initialize("0.0.0.0", port))
    {
        LOG_ERROR("Failed to initialize network");
        return false;
    }

    RegisterNetworkHandlers();

    auto& gameEngine = GameEngine::Instance();
    if (!gameEngine.Initialize())
    {
        LOG_ERROR("Failed to initialize game engine");
        return false;
    }

    network.Start();
    gameEngine.Start();

    LOG_INFO("MMO Server initialized successfully");
    LOG_INFO("Server running on port ", port);
    LOG_INFO("Press Ctrl+C to shutdown");

    return true;
}

void ShutdownServer()
{
    LOG_INFO("Shutting down MMO Server...");

    auto& gameEngine = GameEngine::Instance();
    gameEngine.Stop();

    auto& network = UDPNetwork::Instance();
    network.Stop();

    auto& threadPool = ThreadPool::Instance();
    threadPool.Stop();

    auto& sessionManager = SessionManager::Instance();
    auto sceneIds = SceneManager::Instance().GetAllSceneIds();
    
    for (SceneId sceneId : sceneIds)
    {
        auto scene = SceneManager::Instance().GetScene(sceneId);
        if (scene)
        {
            auto players = scene->GetAllPlayers();
            for (auto& player : players)
            {
                FileStorage::Instance().SavePlayer(player);
            }
        }
    }

    network.Shutdown();

    LOG_INFO("MMO Server shutdown complete");
}

void PrintServerStatus()
{
    auto& sessionManager = SessionManager::Instance();
    auto& sceneManager = SceneManager::Instance();
    auto& gameEngine = GameEngine::Instance();

    LOG_INFO("--- Server Status ---");
    LOG_INFO("Current tick: ", gameEngine.GetCurrentTick());
    LOG_INFO("Delta time: ", gameEngine.GetDeltaTime(), "s");
    LOG_INFO("Active sessions: ", sessionManager.GetSessionCount());
    LOG_INFO("Scenes: ", sceneManager.GetSceneCount());
    
    auto sceneIds = sceneManager.GetAllSceneIds();
    for (SceneId sceneId : sceneIds)
    {
        auto scene = sceneManager.GetScene(sceneId);
        if (scene)
        {
            LOG_INFO("  Scene ", sceneId, " (", scene->GetName(), "): ", 
                     scene->GetPlayerCount(), " players");
        }
    }
    
    LOG_INFO("---------------------");
}

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    Logger::Instance().SetLogFile("server.log");
    Logger::Instance().SetLogLevel(LogLevel::Debug);

    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    if (!InitializeServer())
    {
        LOG_ERROR("Server initialization failed");
        ShutdownServer();
        return 1;
    }

    uint64_t lastStatusTick = 0;
    const uint64_t STATUS_INTERVAL = 300;

    while (g_running)
    {
        auto& gameEngine = GameEngine::Instance();
        uint64_t currentTick = gameEngine.GetCurrentTick();
        
        if (currentTick - lastStatusTick >= STATUS_INTERVAL)
        {
            PrintServerStatus();
            lastStatusTick = currentTick;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    ShutdownServer();
    return 0;
}
