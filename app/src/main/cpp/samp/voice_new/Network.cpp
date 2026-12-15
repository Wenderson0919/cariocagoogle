#include "../main.h"
#include "../game/game.h"
#include "../net/netgame.h"

#include "Network.h"
#include <cerrno>
#include <sys/time.h>

extern CNetGame *pNetGame;

const char* Network::CariocaVoiceConnectionStatus() noexcept {
    if(!Network::initStatus) return "VOIP: modulo inativo";
    switch(Network::connectionStatus.load()) {
        case ConnectionStatus::RNConnecting: return "VOIP: aguardando servidor";
        case ConnectionStatus::SVConnecting: return "VOIP: aguardando UDP";
        case ConnectionStatus::Connected: return nullptr;
        default: return "VOIP: desconectado";
    }
}

bool Network::Init() noexcept
{
    if(Network::initStatus)
        return false;

    FLog("[sv:dbg:network:init] : module initializing...");

    Network::socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if(Network::socketHandle == INVALID_SOCKET) return false;

    if (const int sendBufferSize { kSendBufferSize }, recvBufferSize { kRecvBufferSize };
            setsockopt(Network::socketHandle, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const void*>
            (&sendBufferSize), sizeof(sendBufferSize)) == SOCKET_ERROR ||
            setsockopt(Network::socketHandle, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const void*>
            (&recvBufferSize), sizeof(recvBufferSize)) == SOCKET_ERROR)
    {
        return false;
    }

    const timeval timeout{0,250000};
    if(setsockopt(Network::socketHandle,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))==SOCKET_ERROR) {
        close(Network::socketHandle); Network::socketHandle=INVALID_SOCKET; return false;
    }
    // call the function so no need raknet file
    /*RakNet::AddConnectCallback(Network::OnRaknetConnect);
    RakNet::AddReceiveCallback(Network::OnRaknetReceive);
    RakNet::AddRpcCallback(Network::OnRaknetRpc);
    RakNet::AddDisconnectCallback(Network::OnRaknetDisconnect);*/

    Network::connectionStatus = ConnectionStatus::Disconnected;

    FLog("[sv:dbg:network:init] : module initialized");

    Network::initStatus = true;

    return true;
}

void Network::Free() noexcept
{
    if(!Network::initStatus)
        return;

    FLog("[sv:dbg:network:free] : module releasing...");

    Network::connectionStatus = ConnectionStatus::Disconnected;

    if(Network::voiceThread.joinable())
        Network::voiceThread.join();

    close(Network::socketHandle);
    Network::socketHandle = INVALID_SOCKET;

    Network::serverIp.clear();
    Network::serverKey = NULL;

    /*ZeroMemory(Network::inputVoicePacket.GetData(),  Network::inputVoicePacket.GetSize());
    ZeroMemory(Network::outputVoicePacket.GetData(), Network::outputVoicePacket.GetSize());*/
    memset(Network::inputVoicePacket.GetData(), 0, Network::inputVoicePacket.GetSize());
    memset(Network::outputVoicePacket.GetData(), 0, Network::outputVoicePacket.GetSize());

    std::lock_guard<std::mutex> lock(controlQueueMutex);
    for(auto & packet : Network::controlQueue) {
        delete packet;
    }
    Network::controlQueue.clear();

    while(!Network::voiceQueue.empty())
        Network::voiceQueue.pop();

    FLog("[sv:dbg:network:free] : module released");

    Network::initStatus = false;
}

bool Network::SendControlPacket(const uint16_t packet, const void *dataAddr, const uint16_t dataSize) noexcept
{
    if(Network::connectionStatus != ConnectionStatus::Connected)
        return false;

    RakNet::BitStream bsSend;

    bsSend.Write<uint8_t>(kRaknetPacketId);

    bsSend.Write<uint16_t>(packet);
    bsSend.Write<uint16_t>(dataSize);

    if(dataAddr != nullptr && dataSize != 0)
    {
        bsSend.Write(static_cast<const char *>(dataAddr), dataSize);
    }

    return pNetGame->GetRakClient()->Send(&bsSend, HIGH_PRIORITY, RELIABLE, 0);
}

bool Network::SendVoicePacket(const void *dataAddr, const uint16_t dataSize) noexcept
{
    if(dataAddr == nullptr || dataSize == 0 || dataSize > kMaxVoiceDataSize)
        return false;

    if(Network::connectionStatus != ConnectionStatus::Connected)
        return false;

    Network::outputVoicePacket->length = dataSize;
    Network::outputVoicePacket->CalcHash();

    std::memcpy(Network::outputVoicePacket->data, dataAddr, dataSize);

    const auto voicePacketAddr = static_cast<const char*>(Network::outputVoicePacket.GetData());
    const auto voicePacketSize = static_cast<int>(Network::outputVoicePacket->GetFullSize());

    const auto sended = send(Network::socketHandle, voicePacketAddr, voicePacketSize, NULL);

    ++Network::outputVoicePacket->packid;

    return sended == voicePacketSize;
}

void Network::EndSequence() noexcept
{
    if (!Network::initStatus)
        return;

    Network::outputVoicePacket->packid = NULL;
}

ControlPacket* Network::ReceiveControlPacket() noexcept
{
    std::lock_guard<std::mutex> lock(controlQueueMutex);
    if(!Network::initStatus || Network::controlQueue.empty())
        return nullptr;

    auto controlPacket = Network::controlQueue.front();
    Network::controlQueue.pop_front();

    return controlPacket;
}

VoicePacketContainerPtr Network::ReceiveVoicePacket() noexcept
{
    if(!Network::initStatus || Network::voiceQueue.empty())
        return nullptr;

    auto voicePacket = std::move(*Network::voiceQueue.front());
    Network::voiceQueue.pop();

    return voicePacket;
}

std::size_t Network::AddConnectCallback(ConnectCallback callback) noexcept
{
    if(!Network::initStatus)  return -1;

    Network::connectCallbacks.emplace_back(callback);
    return Network::connectCallbacks.size() - 1;
}

std::size_t Network::AddSvConnectCallback(SvConnectCallback callback) noexcept
{
    if(!Network::initStatus) return -1;

    Network::svConnectCallbacks.emplace_back(std::move(callback));
    return Network::svConnectCallbacks.size() - 1;
}

std::size_t Network::AddSvInitCallback(SvInitCallback callback) noexcept
{
    if(!Network::initStatus) return -1;

    Network::svInitCallbacks.emplace_back(std::move(callback));
    return Network::svInitCallbacks.size() - 1;
}

std::size_t Network::AddDisconnectCallback(DisconnectCallback callback) noexcept
{
    if(!Network::initStatus) return -1;


    Network::disconnectCallbacks.emplace_back(std::move(callback));
    return Network::disconnectCallbacks.size() - 1;
}


void Network::VoiceThread() noexcept
{
    VoicePacket keepAlivePacket;
    // Do not depend on rendering to advance the network heartbeat.
    using HeartbeatClock = std::chrono::steady_clock;
    auto keepAliveLastTime=HeartbeatClock::now();
    bool firstHeartbeat=true;
    bool heartbeatError=false;

    //ZeroMemory(&keepAlivePacket, sizeof(keepAlivePacket));
    memset(&keepAlivePacket, 0, sizeof(keepAlivePacket));

    keepAlivePacket.svrkey = Network::serverKey;
    keepAlivePacket.packet = SV::VoicePacketType::keepAlive;
    keepAlivePacket.packid = NULL;
    keepAlivePacket.length = NULL;
    keepAlivePacket.sender = NULL;
    keepAlivePacket.stream = NULL;
    keepAlivePacket.CalcHash();

    while(true)
    {
        const auto curStatus = Network::connectionStatus.load();

        if(curStatus == ConnectionStatus::Disconnected) break;

        // Sending keep-alive packets...
        // -----------------------------------------------------------------

        const auto curTime=HeartbeatClock::now();
        if(firstHeartbeat || curTime-keepAliveLastTime>=std::chrono::milliseconds(kKeepAliveInterval)) {
            const auto sent=send(Network::socketHandle, reinterpret_cast<const char*>(&keepAlivePacket),
                                 sizeof(keepAlivePacket), 0);
            const bool failed=sent!=static_cast<decltype(sent)>(sizeof(keepAlivePacket));
            if(firstHeartbeat || failed!=heartbeatError) {
                if(failed) LogVoice("[carioca] heartbeat UDP falhou: errno=%d",errno);
                else LogVoice("[carioca] heartbeat UDP enviado (nao confirma recebimento)");
            }
            firstHeartbeat=false;
            heartbeatError=failed;
            keepAliveLastTime=curTime;
        }

        // Receiving voice packets...
        // -----------------------------------------------------------------

        if(curStatus != ConnectionStatus::Connected)
        {
            SleepForMilliseconds(100);
            continue;
        }

        const auto received = recv(Network::socketHandle,
                                   static_cast<char*>(Network::inputVoicePacket.GetData()),
                                   Network::inputVoicePacket.GetSize(), NULL);

        if(received == SOCKET_ERROR) {
            if(errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR) continue;
            LogVoice("[carioca] erro UDP VOIP: %d",errno); break;
        }

        if(received < static_cast<decltype(received)>(sizeof(VoicePacket)))
            continue;

        if(!Network::inputVoicePacket->CheckHeader()) continue;
        if(received != Network::inputVoicePacket->GetFullSize()) continue;
        if(Network::inputVoicePacket->packet == SV::VoicePacketType::keepAlive) continue;

        Network::voiceQueue.try_emplace(MakeVoicePacketContainer(Network::inputVoicePacket));
    }
}

void Network::OnRaknetConnect(const char *ip, const uint32_t port) noexcept
{
    if(!Network::initStatus)
        return;

    FLog("[dbg:raknet:client:connect] : connecting to game server '*.*.*.*:****'...", ip, port);

    Network::serverIp = ip;

    if(Network::connectionStatus == ConnectionStatus::Disconnected)
    {
        for(const auto& connectCallback : Network::connectCallbacks)
        {
            if(connectCallback != nullptr)
                connectCallback(Network::serverIp, port);
        }
    }

    Network::connectionStatus = ConnectionStatus::RNConnecting;

    FLog("[dbg:raknet:client:connect] : connected");
}

bool Network::OnRaknetRpc(const int id, RakNet::BitStream& parameters) noexcept
{
    if(!Network::initStatus || id != kRaknetConnectRcpId)
        return true;

    if(Network::svConnectCallbacks.empty())
        return true;

    SV::ConnectPacket stData {};

    for(const auto& svConnectCallback : Network::svConnectCallbacks)
    {
        if(svConnectCallback != nullptr)
            svConnectCallback(stData);
    }

    parameters.Write(reinterpret_cast<const char*>(&stData), sizeof(stData));
    LogVoice("[carioca] extensao SampVoice enviada no ClientJoin (protocolo %u)",unsigned(stData.version));

    FLog("[sv:dbg:network:connect] : raknet connecting... "
        "(version:%hhu;micro:%hhu)", stData.version, stData.micro);

    return true;
}

bool Network::OnRaknetReceive(Packet* packet) noexcept
{
    if(!Network::initStatus || !packet || !packet->data || packet->length<5 || *packet->data!=kRaknetPacketId) return false;
    RakNet::BitStream bs((unsigned char*)packet->data, packet->length, false);
    bs.IgnoreBits(8);
    auto controlPacketPtr = new ControlPacket();
    if(!bs.Read(controlPacketPtr->packet) || !bs.Read(controlPacketPtr->length) ||
       bs.GetNumberOfUnreadBits()<static_cast<int>(controlPacketPtr->length)*8) {
        delete controlPacketPtr; return false;
    }
    controlPacketPtr->data = new uint8_t[controlPacketPtr->length];
    if(controlPacketPtr->length && !bs.Read(reinterpret_cast<char*>(controlPacketPtr->data),controlPacketPtr->length)) {
        delete[] controlPacketPtr->data; delete controlPacketPtr; return false;
    }

    //  memcpy(controlPacketPtr, packet->data, sizeof(ControlPacket));
    //controlPacketPtr = reinterpret_cast<ControlPacket*>(packet->data + sizeof(uint8_t));

    switch(controlPacketPtr->packet)
    {
        case SV::ControlPacketType::serverInfo:
        {
            if(controlPacketPtr->length != sizeof(SV::ServerInfoPacket)) {
                delete[] controlPacketPtr->data; delete controlPacketPtr; return false;
            }
            const auto stData = *reinterpret_cast<SV::ServerInfoPacket*>(controlPacketPtr->data);
            delete[] controlPacketPtr->data; delete controlPacketPtr;
            LogVoice("[carioca] serverInfo recebido; porta UDP %u",unsigned(stData.serverPort));

            FLog("[sv:dbg:network:serverInfo] : connecting to voiceserver "
                "'*.*.*.*:%hu'...", Network::serverIp.c_str(), stData.serverPort);

            sockaddr_in serverAddress {};

            serverAddress.sin_family = AF_INET;
            serverAddress.sin_addr.s_addr = inet_addr(Network::serverIp.c_str());
            serverAddress.sin_port = htons(stData.serverPort);

            if (connect(Network::socketHandle, reinterpret_cast<const sockaddr*>(&serverAddress),
                        sizeof(serverAddress)) == SOCKET_ERROR)
            {
                FLog("[sv:err:network:serverInfo] : connect error.");
                return false;
            }

            Network::serverKey = stData.serverKey;

            Network::outputVoicePacket->svrkey = Network::serverKey;
            Network::outputVoicePacket->packet = SV::VoicePacketType::voicePacket;
            Network::outputVoicePacket->packid = NULL;
            Network::outputVoicePacket->length = NULL;
            Network::outputVoicePacket->sender = NULL;
            Network::outputVoicePacket->stream = NULL;
            Network::outputVoicePacket->CalcHash();

            LogVoice("[carioca] servidor de voz informou porta UDP %u", unsigned(stData.serverPort));
            Network::connectionStatus = ConnectionStatus::SVConnecting;

            if(!Network::voiceThread.joinable()) Network::voiceThread = std::thread(Network::VoiceThread);
        }
            break;
        case SV::ControlPacketType::pluginInit:
        {
            if(controlPacketPtr->length != sizeof(SV::PluginInitPacket)) {
                delete[] controlPacketPtr->data; delete controlPacketPtr; return false;
            }
            const auto stData = *reinterpret_cast<SV::PluginInitPacket*>(controlPacketPtr->data);
            delete[] controlPacketPtr->data; delete controlPacketPtr;
            LogVoice("[carioca] pluginInit recebido; canal de voz conectado");

            FLog("[sv:dbg:network:pluginInit] : plugin init packet "
                "(bitrate:%u;mute:%hhu)", stData.bitrate, stData.mute);

            for(const auto& svInitCallback : Network::svInitCallbacks)
            {
                if(svInitCallback != nullptr)
                    svInitCallback(stData);
            }

            Network::connectionStatus = ConnectionStatus::Connected;
        }
            break;
        default:
        {
            std::lock_guard<std::mutex> lock(controlQueueMutex);
            Network::controlQueue.push_back(controlPacketPtr);
        }
    }

    return false;
}

void Network::OnRaknetDisconnect() noexcept
{
    if(!Network::initStatus)
        return;

    FLog("[sv:dbg:network:disconnect] : raknet disconnected");

    if(Network::connectionStatus != ConnectionStatus::Disconnected)
    {
        for(const auto& disconnectCallback : Network::disconnectCallbacks)
        {
            if(disconnectCallback != nullptr)
                disconnectCallback();
        }
    }

    Network::connectionStatus = ConnectionStatus::Disconnected;

    if(Network::voiceThread.joinable())
        Network::voiceThread.join();

    Network::serverIp.clear();
    Network::serverKey = NULL;

    /*ZeroMemory(Network::inputVoicePacket.GetData(), Network::inputVoicePacket.GetSize());
    ZeroMemory(Network::outputVoicePacket.GetData(), Network::outputVoicePacket.GetSize());*/
    memset(Network::inputVoicePacket.GetData(), 0, Network::inputVoicePacket.GetSize());
    memset(Network::outputVoicePacket.GetData(), 0, Network::outputVoicePacket.GetSize());

    std::lock_guard<std::mutex> lock(controlQueueMutex);
    for(auto & packet : Network::controlQueue) {
        delete[] packet->data;
        delete packet;
    }
    Network::controlQueue.clear();

    while (!Network::voiceQueue.empty())
        Network::voiceQueue.pop();
}