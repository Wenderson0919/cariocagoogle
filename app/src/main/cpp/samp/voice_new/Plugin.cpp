#include "../main.h"
#include "../gui/gui.h"

#include "Plugin.h"
#include <atomic>
#include <jni.h>

#include "include/util/Timer.h"

#include "Record.h"
#include "Playback.h"
#include "Network.h"
//#include "BlackList.h"
#include "PluginConfig.h"
#include "MicroIcon.h"
#include "SpeakerList.h"
//#include "PluginMenu.h"
#include "GlobalStream.h"
#include "StreamAtPoint.h"
#include "StreamAtVehicle.h"
#include "StreamAtPlayer.h"
#include "StreamAtObject.h"

#include "../audiostream.h"
extern CAudioStream* pAudioStream;

extern UI* pUI;
namespace {
    std::atomic<bool> cbMicPermission{false}, cbMicRequest{false}, cbMicCancel{false};
    bool cbVoiceHandshake=false;
    uint32_t cbVoiceBitrate=0, cbLastRecordAttempt=0;
}
extern "C" JNIEXPORT void JNICALL Java_com_nexion_online_SAMP_nativeCariocaMicPermission(JNIEnv*, jobject, jboolean granted) {
    const bool allowed=granted==JNI_TRUE;
    if(cbMicPermission.exchange(allowed) && !allowed) cbMicCancel.store(true);
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_nexion_online_SAMP_nativeCariocaTakeMicRequest(JNIEnv*, jobject) {
    return cbMicRequest.exchange(false) ? JNI_TRUE : JNI_FALSE;
}
bool Plugin::CariocaVoicePermitted() noexcept { return cbMicPermission.load(); }
void Plugin::CariocaRequestVoicePermission() noexcept { cbMicRequest.store(true); }
const char* Plugin::CariocaVoiceStatus() noexcept {
    if(!CariocaVoicePermitted()) return "Permitir microfone";
    if(const char* state=Network::CariocaVoiceConnectionStatus()) return state;
    if(!cbVoiceHandshake) return "VOIP: aguardando inicializacao";
    if(!Samp::IsLoaded()) return "VOIP: modulo nao carregado";
    if(Plugin::muteStatus) return "VOIP: silenciado";
    if(!PluginConfig::GetMicroEnable()) return "VOIP: desativado";
    if(!Record::CariocaReady()) return "Segure para inicializar voz";
    return nullptr;
}

bool Plugin::OnPluginLoad() noexcept
{
    if(!Render::Init())
    {
        LogVoice("[sv:err:plugin] : failed to init render module");
        return false;
    }

    Render::AddDeviceInitCallback(Plugin::OnDeviceInit);
    Render::AddRenderCallback(Plugin::OnRender);
    Render::AddDeviceFreeCallback(Plugin::OnDeviceFree);

    return true;
}

bool Plugin::OnSampLoad() noexcept
{
    if(!Samp::Init())
    {
        LogVoice("[sv:err:plugin] : failed to init samp");
        Render::Free();
        return false;
    }

    Samp::AddLoadCallback(Plugin::OnInitGame);
    Samp::AddExitCallback(Plugin::OnExitGame);

    if(!Network::Init())
    {
        LogVoice("[sv:err:plugin] : failed to init network");
        Render::Free();
        Samp::Free();
        return false;
    }

    Network::AddConnectCallback(Plugin::ConnectHandler);
    Network::AddSvConnectCallback(Plugin::PluginConnectHandler);
    Network::AddSvInitCallback(Plugin::PluginInitHandler);
    Network::AddDisconnectCallback(Plugin::DisconnectHandler);

    if(!Playback::Init())
    {
        LogVoice("[sv:err:plugin] : failed to init playback");
        Render::Free();
        Samp::Free();
        Network::Free();
        return false;
    }

    return true;
}

void Plugin::OnInitGame() noexcept
{
    // ~ none
}

void Plugin::OnExitGame() noexcept
{
    cbVoiceHandshake=false; cbVoiceBitrate=0; cbLastRecordAttempt=0; cbMicRequest.store(false);
    if(pUI) pUI->CancelCariocaVoice();
    Network::Free();

    Plugin::streamTable.clear();

    Record::Free();
    Playback::Free();
}

int MicType = 1; //1. classbutton 2. imgui
void Plugin::MainLoop()
{
    if(!Samp::IsLoaded()) return;

    while(const auto controlPacket = Network::ReceiveControlPacket())
    {
        Plugin::ControlPacketHandler(*controlPacket);
        delete[] controlPacket->data;
        delete controlPacket;
    }

    while(const auto voicePacket = Network::ReceiveVoicePacket())
    {
        const auto& voicePacketRef = *voicePacket;

        const auto iter = Plugin::streamTable.find(voicePacketRef->stream);
        if(iter == Plugin::streamTable.end()) continue;

        iter->second->Push(*&voicePacketRef);
    }
    
    for(const auto& stream : Plugin::streamTable)
        stream.second->Tick();

    Playback::Tick();
    Record::Tick();

    constexpr uint8_t defaultKey=0x42;
    if(cbMicCancel.exchange(false) && pUI) pUI->CancelCariocaVoice();
    const bool localHeld=pUI && pUI->CariocaVoiceHeld() && CariocaVoicePermitted();
    if(localHeld && cbVoiceHandshake && !Record::CariocaReady() && !Plugin::muteStatus && PluginConfig::GetMicroEnable()) {
        const uint32_t now=GetTickCount();
        if(!cbLastRecordAttempt || now-cbLastRecordAttempt>=2000u) {
            cbLastRecordAttempt=now;
            if(!Record::Init(cbVoiceBitrate)) LogVoice("[carioca] falha ao inicializar microfone; confira permissao e BASS");
        }
    }
    const bool held=localHeld && CariocaVoiceReady();
    if(held && !Plugin::recordStatus) {
        if(Record::StartRecording()) {
            SV::PressKeyPacket packet{}; packet.keyId=defaultKey;
            if(Network::SendControlPacket(SV::ControlPacketType::pressKey,&packet,sizeof(packet))) {
                Plugin::recordStatus=true;
            } else {
                Record::StopRecording();
                if(pUI) pUI->CancelCariocaVoice();
            }
        } else if(pUI) pUI->CancelCariocaVoice();
    }
    if(!held && (Plugin::recordStatus || Record::IsRecording())) {
        Record::StopRecording();
        if(Plugin::recordStatus) {
            SV::ReleaseKeyPacket packet{}; packet.keyId=defaultKey;
            Network::SendControlPacket(SV::ControlPacketType::releaseKey,&packet,sizeof(packet));
        }
        Plugin::recordStatus=false;
        Network::EndSequence();
    }
    // Never send audio after the local press has ended.
    if(held && Plugin::recordStatus && Record::IsRecording()) {
        uint8_t frameBuffer[Network::kMaxVoiceDataSize];
        if(const auto frameSize=Record::GetFrame(frameBuffer,sizeof(frameBuffer)))
            Network::SendVoicePacket(frameBuffer,frameSize);
    }

}

bool Plugin::CariocaVoiceReady() noexcept {
    return CariocaVoicePermitted() && cbVoiceHandshake && Record::CariocaReady() && !Plugin::muteStatus && PluginConfig::GetMicroEnable();
}
bool Plugin::CariocaVoiceTransmitting() noexcept {
    return CariocaVoiceReady() && Plugin::recordStatus && Record::IsRecording();
}

void Plugin::ConnectHandler(const std::string& serverIp, const uint16_t serverPort)
{
    // ~ none
}

void Plugin::PluginConnectHandler(SV::ConnectPacket& connectStruct)
{
    connectStruct.signature = SV::kSignature;
    connectStruct.version = SV::kVersion;
    // Android permission may be granted after the handshake. This is capability,
    // not permission to start recording; actual capture is gated by Android and local touch.
    connectStruct.micro = true;
    LogVoice("[carioca] anunciando capacidade de voz, protocolo %u", unsigned(connectStruct.version));
}

bool Plugin::PluginInitHandler(const SV::PluginInitPacket& initPacket)
{
    Plugin::muteStatus = initPacket.mute;

    cbVoiceBitrate=initPacket.bitrate;
    cbVoiceHandshake=true;
    cbLastRecordAttempt=0;
    LogVoice("[carioca] handshake VOIP recebido; aguardando toque e permissao");

    return true;
}

void Plugin::ControlPacketHandler(const ControlPacket& controlPacket)
{
    switch(controlPacket.packet)
    {
        case SV::ControlPacketType::muteEnable:
        {
            if(controlPacket.length != 0) break;

            LogVoice("[sv:dbg:plugin:muteenable]");

            Plugin::muteStatus = true;
            if(pUI) pUI->CancelCariocaVoice();
            Record::StopRecording();
            Network::EndSequence();
            Plugin::recordStatus = false;
            Plugin::recordBusy = false;
        } 
        break;
        case SV::ControlPacketType::muteDisable:
        {
            if(controlPacket.length != 0) break;

            LogVoice("[sv:dbg:plugin:mutedisable]");

            Plugin::muteStatus = false;
        } 
        break;
        case SV::ControlPacketType::startRecord:
            // The server cannot activate a player's microphone without a local press.
            break;
        case SV::ControlPacketType::stopRecord:
            if(controlPacket.length != 0) break;
            if(pUI) pUI->CancelCariocaVoice();
            Record::StopRecording();
            Network::EndSequence();
            Plugin::recordStatus=false;
            Plugin::recordBusy=false;
            break;
        case SV::ControlPacketType::addKey:
        {
            const auto& stData = *reinterpret_cast<const SV::AddKeyPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:addkey] : keyid(0x%hhx)", stData.keyId);
            LogVoice("[dbg:keyfilter] : adding key (0x%hhx)", stData.keyId); // xd fake

            //KeyFilter::AddKey(stData.keyId);
        } 
        break;
        case SV::ControlPacketType::removeKey:
        {
            const auto& stData = *reinterpret_cast<const SV::RemoveKeyPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:removekey] : keyid(0x%hhx)", stData.keyId);
            LogVoice("[dbg:keyfilter] : removing key (0x%hhx)", stData.keyId); // xd fake

            //KeyFilter::RemoveKey(stData.keyId);
        } 
        break;
        case SV::ControlPacketType::removeAllKeys:
        {
            if(controlPacket.length) break;

            LogVoice("[sv:dbg:plugin:removeallkeys]");
            LogVoice("[dbg:keyfilter] : removing all keys"); // xd fake

            //KeyFilter::RemoveAllKeys();
        } 
        break;
        case SV::ControlPacketType::createGStream:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateGStreamPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:creategstream] : stream(%p), color(0x%x), name(%s)",
                stData.stream, stData.color, stData.color ? stData.name : "");

            const auto& streamPtr = Plugin::streamTable[stData.stream] =
                MakeGlobalStream(stData.color, stData.name);

            streamPtr->AddPlayCallback(SpeakerList::OnSpeakerPlay);
            streamPtr->AddStopCallback(SpeakerList::OnSpeakerStop);
        } 
        break;
        case SV::ControlPacketType::createLPStream:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateLPStreamPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:createlpstream] : "
                "stream(%p), dist(%.2f), pos(%.2f;%.2f;%.2f), color(0x%x), name(%s)",
                stData.stream, stData.distance, stData.position.x, stData.position.y, stData.position.z,
                stData.color, stData.color ? stData.name : "");

            const auto& streamPtr = Plugin::streamTable[stData.stream] =
                MakeStreamAtPoint(stData.color, stData.name, stData.distance, stData.position);

            streamPtr->AddPlayCallback(SpeakerList::OnSpeakerPlay);
            streamPtr->AddStopCallback(SpeakerList::OnSpeakerStop);
        } 
        break;
        case SV::ControlPacketType::createLStreamAtVehicle:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateLStreamAtPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:createlstreamatvehicle] : "
                "stream(%p), dist(%.2f), vehicle(%hu), color(0x%x), name(%s)",
                stData.stream, stData.distance, stData.target,
                stData.color, stData.color ? stData.name : "");

            const auto& streamPtr = Plugin::streamTable[stData.stream] =
                MakeStreamAtVehicle(stData.color, stData.name, stData.distance, stData.target);

            streamPtr->AddPlayCallback(SpeakerList::OnSpeakerPlay);
            streamPtr->AddStopCallback(SpeakerList::OnSpeakerStop);
        } 
        break;
        case SV::ControlPacketType::createLStreamAtPlayer:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateLStreamAtPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:createlstreamatplayer] : "
                "stream(%p), dist(%.2f), player(%hu), color(0x%x), name(%s)",
                stData.stream, stData.distance, stData.target,
                stData.color, stData.color ? stData.name : "");

            const auto& streamPtr = Plugin::streamTable[stData.stream] =
                MakeStreamAtPlayer(stData.color, stData.name, stData.distance, stData.target);

            streamPtr->AddPlayCallback(SpeakerList::OnSpeakerPlay);
            streamPtr->AddStopCallback(SpeakerList::OnSpeakerStop);
        } 
        break;
        case SV::ControlPacketType::createLStreamAtObject:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateLStreamAtPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:createlstreamatobject] : "
                "stream(%p), dist(%.2f), object(%hu), color(0x%x), name(%s)",
                stData.stream, stData.distance, stData.target,
                stData.color, stData.color ? stData.name : "");

            const auto& streamPtr = Plugin::streamTable[stData.stream] =
                MakeStreamAtObject(stData.color, stData.name, stData.distance, stData.target);

            streamPtr->AddPlayCallback(SpeakerList::OnSpeakerPlay);
            streamPtr->AddStopCallback(SpeakerList::OnSpeakerStop);
        } 
        break;
        case SV::ControlPacketType::updateLStreamDistance:
        {
            const auto& stData = *reinterpret_cast<const SV::UpdateLStreamDistancePacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:updatelpstreamdistance] : stream(%p), dist(%.2f)",
                stData.stream, stData.distance);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            static_cast<LocalStream*>(iter->second.get())->SetDistance(stData.distance);
        } 
        break;
        case SV::ControlPacketType::updateLPStreamPosition:
        {
            const auto& stData = *reinterpret_cast<const SV::UpdateLPStreamPositionPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:updatelpstreamcoords] : stream(%p), pos(%.2f;%.2f;%.2f)",
                stData.stream, stData.position.x, stData.position.y, stData.position.z);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            static_cast<StreamAtPoint*>(iter->second.get())->SetPosition(stData.position);
        } 
        break;
        case SV::ControlPacketType::deleteStream:
        {
            const auto& stData = *reinterpret_cast<const SV::DeleteStreamPacket*>(controlPacket.data);
            if (controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:deletestream] : stream(%p)", stData.stream);

            Plugin::streamTable.erase(stData.stream);
        } 
        break;
        case SV::ControlPacketType::setStreamParameter:
        {
            const auto& stData = *reinterpret_cast<const SV::SetStreamParameterPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:streamsetparameter] : stream(%p), parameter(%hhu), value(%.2f)",
                stData.stream, stData.parameter, stData.value);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            iter->second->SetParameter(stData.parameter, stData.value);
        } 
        break;
        case SV::ControlPacketType::slideStreamParameter:
        {
            const auto& stData = *reinterpret_cast<const SV::SlideStreamParameterPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:streamslideparameter] : "
                "stream(%p), parameter(%hhu), startvalue(%.2f), endvalue(%.2f), time(%u)",
                stData.stream, stData.parameter, stData.startvalue, stData.endvalue, stData.time);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            iter->second->SlideParameter(stData.parameter, stData.startvalue, stData.endvalue, stData.time);
        } 
        break;
        case SV::ControlPacketType::createEffect:
        {
            const auto& stData = *reinterpret_cast<const SV::CreateEffectPacket*>(controlPacket.data);
            if(controlPacket.length < sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:effectcreate] : "
                "stream(%p), effect(%p), number(%hhu), priority(%d)",
                stData.stream, stData.effect, stData.number, stData.priority);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            iter->second->EffectCreate(stData.effect, stData.number, stData.priority,
                stData.params, controlPacket.length - sizeof(stData));
        } 
        break;
        case SV::ControlPacketType::deleteEffect:
        {
            const auto& stData = *reinterpret_cast<const SV::DeleteEffectPacket*>(controlPacket.data);
            if(controlPacket.length != sizeof(stData)) break;

            LogVoice("[sv:dbg:plugin:effectdelete] : stream(%p), effect(%p)",
                stData.stream, stData.effect);

            const auto iter = Plugin::streamTable.find(stData.stream);
            if(iter == Plugin::streamTable.end()) break;

            iter->second->EffectDelete(stData.effect);
        } 
        break;
    }
}

void Plugin::DisconnectHandler()
{
    cbVoiceHandshake=false; cbVoiceBitrate=0; cbLastRecordAttempt=0; cbMicRequest.store(false);
    if(pUI) pUI->CancelCariocaVoice();
    Plugin::streamTable.clear();

    Plugin::muteStatus = false;
    Plugin::recordStatus = false;
    Plugin::recordBusy = false;

    Record::Free();
}

void Plugin::OnDeviceInit()
{
    FLog("Plugin::OnDeviceInit()");
    SpeakerList::Init();
	MicroIcon::Init();
}

void Plugin::OnRender()
{
    Timer::Tick();
    Plugin::MainLoop();
    SpeakerList::Render();
}

void Plugin::OnDeviceFree()
{
    SpeakerList::Free();
    MicroIcon::Free();
}

bool Plugin::muteStatus { false };
bool Plugin::recordStatus { false };
bool Plugin::recordBusy { false };
int Plugin::MicRecord{ 0 };
int Plugin::MicPress{ 0 };

std::map<uint32_t, StreamPtr> Plugin::streamTable;