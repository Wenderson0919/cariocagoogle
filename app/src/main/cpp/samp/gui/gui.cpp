#include "../main.h"
#include "../main.h"
#include "../game/game.h"
#include "../game/RW/rwcore.h"
#include "../game/RW/RenderWare.h"
#include "../net/netgame.h"
#include "gui.h"
#include "../playertags.h"
#include "../net/playerbubblepool.h"
#include "vendor/str_obfuscator/str_obfuscator.hpp"
// voice
#include "../voice_new/Plugin.h"
#include "../voice_new/MicroIcon.h"
#include "../voice_new/SpeakerList.h"
#include <cmath>
#include <algorithm>
#include <ctime>
#include "../voice_new/Network.h"

#include "../gui/samp_widgets/voicebutton.h"
#include "game/Textures/TextureDatabaseRuntime.h"
#include "game/Streaming.h"
#include "game/Pools.h"
#include "nexion_minimap.h"
#include "nexioncontrols.h"
#include "nexiondeath.h"
#include "CariocaMicPixels.h"
#include "../game/pad.h"
#include "../game/CariocaReticlePixels.h"
#include <atomic>
#include <cstring>
#include "../game/Widgets/TouchInterface.h"
#include "../java/jniutil.h"

extern CNetGame* pNetGame;
extern CPlayerTags* pPlayerTags;
extern UI* pUI;
extern CGame* pGame;
extern CJavaWrapper* pJavaWrapper;
//RwTexture* logo = nullptr;
UI::UI(const ImVec2& display_size, const std::string& font_path)
        : Widget(), ImGuiWrapper(display_size, font_path)
{
    UISettings::Initialize(display_size);
    this->setFixedSize(display_size);

    // Valores seguros ate o primeiro estado de veiculo ser recebido.
    bEngine = 0;
    bLights = 0;
    bDoor = 0;
    bMeliage = 0;
    m_fuel = 0;
    m_hunger = 100;
    m_thirst = 100;
    bHealth = 0;

    //logo = (RwTexture*)CUtil::LoadTextureFromDB("mobile", "logo");
}

bool UI::initialize()
{
    if (!ImGuiWrapper::initialize()) return false;

    m_splashScreen = new SplashScreen();
    this->addChild(m_splashScreen);
    m_splashScreen->setFixedSize(size());
    m_splashScreen->setPosition(ImVec2(0.0f, 0.0f));
    m_splashScreen->setVisible(true);

    m_chat = new Chat();
    this->addChild(m_chat);
    m_chat->setFixedSize(UISettings::chatSize());
    m_chat->setPosition(UISettings::chatPos());
    m_chat->setItemSize(UISettings::chatItemSize());
    m_chat->setVisible(false);

    m_buttonPanel = new ButtonPanel();
    this->addChild(m_buttonPanel);
    m_buttonPanel->setFixedSize(UISettings::buttonPanelSize());
    m_buttonPanel->setPosition(UISettings::buttonPanelPos());
    m_buttonPanel->setVisible(false);

    m_voiceButton = new VoiceButton();
    this->addChild(m_voiceButton);
    m_voiceButton->setFixedSize(UISettings::buttonVoiceSize());
    m_voiceButton->setPosition(UISettings::buttonVoicePos());
    m_voiceButton->setVisible(false);

    m_spawn = new Spawn();
    this->addChild(m_spawn);
    m_spawn->setFixedSize(UISettings::spawnSize());
    m_spawn->setPosition(UISettings::spawnPos());
    m_spawn->setVisible(false);

    m_dialog = new Dialog();
    this->addChild(m_dialog);
    m_dialog->setVisible(false);
    m_dialog->setMinSize(UISettings::dialogMinSize());
    m_dialog->setMaxSize(UISettings::dialogMaxSize());

    m_keyboard = new Keyboard();
    this->addChild(m_keyboard);
    m_keyboard->setFixedSize(UISettings::keyboardSize());
    m_keyboard->setPosition(UISettings::keyboardPos());
    m_keyboard->setVisible(false);

    m_playerTabList = new PlayerTabList();
    this->addChild(m_playerTabList);
    m_playerTabList->setMinSize(UISettings::dialogMinSize());
    m_playerTabList->setMaxSize(UISettings::dialogMaxSize());
    m_playerTabList->setVisible(false);

    label = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label);

    // Adicionado por último para sempre ficar acima do HUD, chat e widgets.
    m_settingsMenu = new NexionSettingsMenu();
    this->addChild(m_settingsMenu);
    m_settingsMenu->setFixedSize(size());
    m_settingsMenu->setPosition(ImVec2(0.0f, 0.0f));
    m_settingsMenu->setVisible(false);

    // A sobreposição de diagnóstico (versão, arquitetura, pacote e horário)
    // foi removida para não ser exibida durante o jogo.

    //InitHudLogo();
    // ==== version ==== //
    //d_label = new Label("", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    //this->addChild(d_label);
    // d_label->setPosition(ImVec2(3.0, 55.0));

    return true;
}

void UI::render()
{
    ImGuiWrapper::render();

    if(pNetGame && pNetGame->GetPlayerPool() && pNetGame->GetPlayerPool()->GetLocalPlayer())
    {
        bool isPlayerActive = pNetGame->GetPlayerPool()->GetLocalPlayer()->m_bIsActive;
        // Morto: os controles não atualizam o pad nem respondem ao toque;
        // a tela de morte assume a tela até a gamemode reanimar o jogador.
        if (isPlayerActive && !NexionDeath::IsPlayerDead())
            NexionControls::SyncPadState();
        else
            NexionControls::Reset();
        if (m_buttonPanel->visible()) m_buttonPanel->setVisible(false);

        // Todas as preferências devem entrar em vigor antes de o jogador ver o
        // HUD. O menu permanece fechado; esta chamada ocorre uma vez por sessão
        // depois que GTA/SAMP terminaram de criar o jogador local.
        if (isPlayerActive && m_settingsMenu)
        {
            m_settingsMenu->applySavedSettingsOnStartup();
        }

        // O botao de voz ficava sobre o minimapa. Ele permanece oculto para
        // deixar o HUD limpo, sem alterar a inicializacao do recurso de voz.
        if (m_voiceButton->visible())
        {
            m_voiceButton->setVisible(false);
        }
    }

    // Os controles nativos do GTA (analogico, soco, tiro, etc) so funcionam
    // quando DisplayHUD está true. O HUD customizado (minimapa, barras,
    // dinheiro) é desenhado separadamente pelo ImGui e nao depende disso.

    ProcessPushedTextdraws();

    if (m_bNeedClearMousePos) {
        ImGuiIO& io = ImGui::GetIO();
        io.MousePos = ImVec2(-1, -1);
        m_bNeedClearMousePos = false;
    }

    //DrawServerTexture(); // render sprite
}

namespace { static void CariocaMicFree(); }
void UI::shutdown()
{
    CancelCariocaVoice();
    CariocaMicFree();
    ImGuiWrapper::shutdown();
}

void UI::ShowConnectionLost()
{
    m_bConnectionLost = true;

    // NÃO pausamos o mundo com CTimer::m_UserPause: isso faz o GTA desenhar o
    // menu de pausa nativo por trás (painel cinza "quadrado" atrás dos textos,
    // visível através do overlay translúcido). O fade de morte que ocorria
    // antes era causado pelo ShutdownForGameModeRestart (SetDead), que já
    // removemos dos caminhos de perda de conexão. O overlay é opaco e o botão
    // leva ao launcher, então não há nada para congelar.
}

void UI::HideConnectionLost()
{
    m_bConnectionLost = false;
}

void UI::RestartConnectionAfterLoss()
{
    RestartGameConnection();
}

namespace
{
    enum class NexionHudIcon
    {
        Pin,
        Clock,
        Coins,
        Wallet,
        Heart,
        Shield,
        Drop,
        Engine,
        Bolt,
        Lock,
        Vehicle,
        Food
    };

    static ImU32 NexionColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255)
    {
        return IM_COL32(r, g, b, a);
    }

    static ImU32 NexionWithOpacity(ImU32 color, float opacity)
    {
        opacity = std::max(0.0f, std::min(1.0f, opacity));
        const unsigned char r = static_cast<unsigned char>((color >> IM_COL32_R_SHIFT) & 0xFF);
        const unsigned char g = static_cast<unsigned char>((color >> IM_COL32_G_SHIFT) & 0xFF);
        const unsigned char b = static_cast<unsigned char>((color >> IM_COL32_B_SHIFT) & 0xFF);
        const unsigned char a = static_cast<unsigned char>(((color >> IM_COL32_A_SHIFT) & 0xFF) * opacity);
        return IM_COL32(r, g, b, a);
    }

    static ImVec2 NexionTextSize(const char* text, float fontSize)
    {
        return ImGui::GetFont()->CalcTextSizeA(fontSize, 100000.0f, 0.0f, text);
    }

    static void DrawNexionCenteredText(ImDrawList* draw, const ImVec2& center, const char* text, float fontSize, ImU32 color)
    {
        const ImVec2 textSize = NexionTextSize(text, fontSize);
        draw->AddText(ImGui::GetFont(), fontSize,
                      ImVec2(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f),
                      color, text);
    }

    static void FormatNexionMoney(int amount, char* out, size_t outSize)
    {
        const bool negative = amount < 0;
        const unsigned int value = negative ? (unsigned int)(-(long long)amount) : (unsigned int)amount;

        char digits[24];
        snprintf(digits, sizeof(digits), "%u", value);

        char grouped[32];
        int length = 0;
        while (digits[length] != '\0') ++length;

        int write = 0;
        for (int i = 0; i < length && write < (int)sizeof(grouped) - 1; ++i)
        {
            if (i > 0 && (length - i) % 3 == 0 && write < (int)sizeof(grouped) - 1)
            {
                grouped[write++] = '.';
            }
            grouped[write++] = digits[i];
        }
        grouped[write] = '\0';

        snprintf(out, outSize, "%sR$ %s,00", negative ? "-" : "", grouped);
    }

    // O texto do dinheiro so muda quando o valor do jogador muda.
    static const char* GetNexionCachedMoneyText(int amount)
    {
        static bool initialized = false;
        static int cachedAmount = 0;
        static char cachedText[48] = "R$ 0,00";

        if (!initialized || cachedAmount != amount)
        {
            cachedAmount = amount;
            initialized = true;
            FormatNexionMoney(amount, cachedText, sizeof(cachedText));
        }
        return cachedText;
    }

    // Horario do relogio do HUD em formato 24h (HH:MM).
    // Usa o horario real do dispositivo.
    static const char* GetNexionTimeText()
    {
        static char cachedText[8] = "00:00";
        static time_t lastUpdate = 0;

        time_t now = time(nullptr);
        if (now != lastUpdate)
        {
            lastUpdate = now;
            struct tm* t = localtime(&now);
            if (t)
            {
                snprintf(cachedText, sizeof(cachedText), "%02d:%02d", t->tm_hour, t->tm_min);
            }
        }
        return cachedText;
    }

    static void DrawNexionIcon(ImDrawList* draw, const ImVec2& center, float size, NexionHudIcon icon, ImU32 color)
    {
        const float h = size * 0.5f;
        const float stroke = size * 0.095f;
        const ImU32 cutout = NexionColor(18, 21, 26, 230);

        switch (icon)
        {
            case NexionHudIcon::Pin:
                draw->AddCircleFilled(ImVec2(center.x, center.y - h * 0.20f), h * 0.43f, color, 12);
                draw->AddTriangleFilled(ImVec2(center.x - h * 0.30f, center.y),
                                        ImVec2(center.x + h * 0.30f, center.y),
                                        ImVec2(center.x, center.y + h * 0.72f), color);
                draw->AddCircleFilled(ImVec2(center.x, center.y - h * 0.20f), h * 0.16f, cutout, 10);
                break;

            case NexionHudIcon::Clock:
                draw->AddCircle(center, h * 0.48f, color, 12, stroke);
                draw->AddLine(center, ImVec2(center.x, center.y - h * 0.28f), color, stroke);
                draw->AddLine(center, ImVec2(center.x + h * 0.22f, center.y + h * 0.15f), color, stroke);
                break;

            case NexionHudIcon::Coins:
                draw->AddCircleFilled(ImVec2(center.x - h * 0.20f, center.y + h * 0.18f), h * 0.30f, color, 10);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.20f, center.y - h * 0.04f), h * 0.30f, color, 10);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.03f, center.y - h * 0.32f), h * 0.30f, color, 10);
                draw->AddCircle(ImVec2(center.x + h * 0.03f, center.y - h * 0.32f), h * 0.13f, cutout, 8, stroke);
                break;

            case NexionHudIcon::Wallet:
                draw->AddRectFilled(ImVec2(center.x - h * 0.58f, center.y - h * 0.38f),
                                    ImVec2(center.x + h * 0.58f, center.y + h * 0.38f), color, h * 0.11f);
                draw->AddRectFilled(ImVec2(center.x + h * 0.04f, center.y - h * 0.12f),
                                    ImVec2(center.x + h * 0.72f, center.y + h * 0.24f), color, h * 0.09f);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.42f, center.y + h * 0.06f), h * 0.055f, cutout, 6);
                break;

            case NexionHudIcon::Heart:
                draw->AddCircleFilled(ImVec2(center.x - h * 0.25f, center.y - h * 0.15f), h * 0.27f, color, 10);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.25f, center.y - h * 0.15f), h * 0.27f, color, 10);
                draw->AddTriangleFilled(ImVec2(center.x - h * 0.50f, center.y - h * 0.04f),
                                        ImVec2(center.x + h * 0.50f, center.y - h * 0.04f),
                                        ImVec2(center.x, center.y + h * 0.58f), color);
                break;

            case NexionHudIcon::Shield:
                draw->PathLineTo(ImVec2(center.x, center.y - h * 0.57f));
                draw->PathLineTo(ImVec2(center.x + h * 0.52f, center.y - h * 0.32f));
                draw->PathLineTo(ImVec2(center.x + h * 0.37f, center.y + h * 0.36f));
                draw->PathLineTo(ImVec2(center.x, center.y + h * 0.62f));
                draw->PathLineTo(ImVec2(center.x - h * 0.37f, center.y + h * 0.36f));
                draw->PathLineTo(ImVec2(center.x - h * 0.52f, center.y - h * 0.32f));
                draw->PathFillConvex(color);
                break;

            case NexionHudIcon::Drop:
                draw->AddCircleFilled(ImVec2(center.x, center.y + h * 0.18f), h * 0.40f, color, 12);
                draw->AddTriangleFilled(ImVec2(center.x - h * 0.34f, center.y),
                                        ImVec2(center.x + h * 0.34f, center.y),
                                        ImVec2(center.x, center.y - h * 0.67f), color);
                break;

            case NexionHudIcon::Engine:
                draw->AddRectFilled(ImVec2(center.x - h * 0.56f, center.y - h * 0.30f),
                                    ImVec2(center.x + h * 0.48f, center.y + h * 0.30f), color, h * 0.08f);
                draw->AddRectFilled(ImVec2(center.x + h * 0.48f, center.y - h * 0.14f),
                                    ImVec2(center.x + h * 0.66f, center.y + h * 0.14f), color, h * 0.04f);
                draw->AddLine(ImVec2(center.x - h * 0.26f, center.y - h * 0.48f),
                              ImVec2(center.x - h * 0.26f, center.y - h * 0.30f), color, stroke);
                break;

            case NexionHudIcon::Bolt:
                draw->AddQuadFilled(ImVec2(center.x - h * 0.10f, center.y - h * 0.62f),
                                    ImVec2(center.x + h * 0.43f, center.y - h * 0.62f),
                                    ImVec2(center.x + h * 0.06f, center.y - h * 0.04f),
                                    ImVec2(center.x - h * 0.34f, center.y - h * 0.04f), color);
                draw->AddTriangleFilled(ImVec2(center.x - h * 0.06f, center.y - h * 0.02f),
                                        ImVec2(center.x + h * 0.28f, center.y - h * 0.02f),
                                        ImVec2(center.x - h * 0.34f, center.y + h * 0.63f), color);
                break;

            case NexionHudIcon::Lock:
                draw->AddRectFilled(ImVec2(center.x - h * 0.46f, center.y - h * 0.03f),
                                    ImVec2(center.x + h * 0.46f, center.y + h * 0.54f), color, h * 0.10f);
                draw->PathArcTo(ImVec2(center.x, center.y - h * 0.02f), h * 0.36f, IM_PI, 0.0f, 10);
                draw->PathStroke(color, false, stroke * 1.55f);
                draw->AddCircleFilled(ImVec2(center.x, center.y + h * 0.20f), h * 0.06f, cutout, 6);
                break;

            case NexionHudIcon::Vehicle:
                draw->AddRectFilled(ImVec2(center.x - h * 0.62f, center.y - h * 0.14f),
                                    ImVec2(center.x + h * 0.62f, center.y + h * 0.32f), color, h * 0.12f);
                draw->AddQuadFilled(ImVec2(center.x - h * 0.34f, center.y - h * 0.14f),
                                    ImVec2(center.x - h * 0.12f, center.y - h * 0.47f),
                                    ImVec2(center.x + h * 0.34f, center.y - h * 0.47f),
                                    ImVec2(center.x + h * 0.54f, center.y - h * 0.14f), color);
                draw->AddCircleFilled(ImVec2(center.x - h * 0.38f, center.y + h * 0.32f), h * 0.16f, cutout, 8);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.38f, center.y + h * 0.32f), h * 0.16f, cutout, 8);
                break;

            case NexionHudIcon::Food:
                draw->AddCircleFilled(ImVec2(center.x - h * 0.08f, center.y + h * 0.05f), h * 0.45f, color, 12);
                draw->AddCircleFilled(ImVec2(center.x + h * 0.34f, center.y - h * 0.24f), h * 0.16f, color, 10);
                draw->AddLine(ImVec2(center.x - h * 0.04f, center.y - h * 0.51f),
                              ImVec2(center.x + h * 0.14f, center.y - h * 0.72f), color, stroke * 1.2f);
                break;
        }
    }

    static const char* GetNexionLocationName()
    {
        // A posicao vem da matriz do ped local. A base nao exporta o texto de
        // zona do GTA, entao o HUD usa as regioes/cidades reais do mapa SA.
        if (!pGame) return "Los Santos";
        CPlayerPed* localPed = pGame->FindPlayerPed();
        if (!localPed || !localPed->m_pPed) return "Los Santos";

        const RwMatrix matrix = localPed->m_pPed->GetMatrix().ToRwMatrix();
        const float x = matrix.pos.x;
        const float y = matrix.pos.y;

        if (x >= 44.0f && x <= 2997.0f && y >= -2893.0f && y <= -768.0f) return "Los Santos";
        if (x >= -2997.0f && x <= -1213.0f && y >= -1115.0f && y <= 1659.0f) return "San Fierro";
        if (x >= 869.0f && x <= 2997.0f && y >= 596.0f && y <= 2997.0f) return "Las Venturas";
        if (x >= -1213.0f && x <= 44.0f && y >= -768.0f && y <= 1659.0f) return "Red County";
        if (x >= -1213.0f && x <= 44.0f && y >= -2893.0f && y < -768.0f) return "Flint County";
        if (x >= -2997.0f && x < -1213.0f && y < -1115.0f) return "Whetstone";
        if (x >= -2997.0f && x < -1213.0f && y > 1659.0f) return "Tierra Robada";
        if (x >= 869.0f && x <= 2997.0f) return "Bone County";
        return "San Andreas";
    }

    // A zona e recalculada a cada oito quadros, pois ela nao muda com rapidez.
    // Isso evita leituras de matriz e classificacao geografica em todo quadro.
    static const char* GetNexionCachedLocationName()
    {
        static const char* cachedLocation = "Los Santos";
        static unsigned char framesUntilUpdate = 0;

        if (framesUntilUpdate == 0)
        {
            cachedLocation = GetNexionLocationName();
            framesUntilUpdate = 8;
        }
        --framesUntilUpdate;
        return cachedLocation;
    }

    static void DrawNexionTopPill(ImDrawList* draw, const ImVec2& pos, float width, float height,
                                  NexionHudIcon icon, const char* value, float scale)
    {
        const ImVec2 end(pos.x + width, pos.y + height);
        // Mesmo raio de borda do cartao de dinheiro, para padronizar todo o topo.
        draw->AddRectFilled(pos, end, NexionColor(17, 20, 25, 190), 9.0f * scale);
        DrawNexionIcon(draw, ImVec2(pos.x + height * 0.48f, pos.y + height * 0.5f), height * 0.42f,
                       icon, NexionColor(248, 248, 248, 255));
        draw->AddText(ImGui::GetFont(), 20.0f * scale,
                      ImVec2(pos.x + height * 0.84f, pos.y + height * 0.28f),
                      NexionColor(244, 246, 249, 255), value);
    }

    static void DrawNexionStatusCell(ImDrawList* draw, const ImVec2& pos, float size,
                                     NexionHudIcon icon, ImU32 accent, float ratio,
                                     float opacity, float /*scale*/)
    {
        const ImVec2 end(pos.x + size, pos.y + size);
        const float clamped = ratio < 0.0f ? 0.0f : (ratio > 1.0f ? 1.0f : ratio);

        // O progresso preenche o cartao de baixo para cima: conforme o valor
        // cai, a parte vazia aparece no topo e desce visualmente pelo cartao.
        draw->AddRectFilled(pos, end, NexionWithOpacity(NexionColor(18, 21, 26, 207), opacity), size * 0.18f);
        if (clamped > 0.0f)
        {
            const ImVec2 fillStart(pos.x, end.y - size * clamped);
            draw->AddRectFilled(fillStart, end, NexionWithOpacity(accent, opacity * 0.74f), size * 0.18f);
        }
        // Sem percentual: o icone maior fica centralizado no proprio cartao.
        DrawNexionIcon(draw, ImVec2(pos.x + size * 0.50f, pos.y + size * 0.50f), size * 0.52f,
                       icon, NexionWithOpacity(NexionColor(250, 251, 252, 255), opacity));
    }

    static void DrawNexionPlayerStatusRow(ImDrawList* draw, const ImVec2& display, float scale,
                                          int health, int armour, int hunger, int thirst, float /*y*/)
    {
        ImVec2 groupCenter{};
        float groupSize = 0.0f;
        float groupOpacity = 1.0f;
        NexionControls::GetEditorHud(NexionControls::kEditorContextOnFoot, 0,
                                     display, groupCenter, groupSize, groupOpacity);
        const float baseCell = 56.0f * scale;
        const float baseGap = 8.0f * scale;
        const float baseWidth = baseCell * 4.0f + baseGap * 3.0f;
        const float groupScale = groupSize > 0.0f ? groupSize / baseWidth : 1.0f;
        const float cell = baseCell * groupScale;
        const float gap = baseGap * groupScale;

        // O colete (escudo) só aparece quando o jogador está com colete; sem ele,
        // os demais cartões refluem e o grupo continua centralizado (sem buraco).
        struct NexionStatusCellDef
        {
            NexionHudIcon icon;
            ImU32 accent;
            float ratio;
        };
        NexionStatusCellDef cells[4];
        int count = 0;
        cells[count++] = { NexionHudIcon::Heart, NexionColor(242, 74, 87, 255), health / 100.0f };
        if (armour > 0)
            cells[count++] = { NexionHudIcon::Shield, NexionColor(86, 145, 238, 255), armour / 100.0f };
        cells[count++] = { NexionHudIcon::Food, NexionColor(247, 177, 66, 255), hunger / 100.0f };
        cells[count++] = { NexionHudIcon::Drop, NexionColor(66, 182, 242, 255), thirst / 100.0f };

        const float rowWidth = cell * count + gap * (count - 1);
        const float startX = groupCenter.x - rowWidth * 0.5f;
        const float rowY = groupCenter.y - cell * 0.5f;
        for (int i = 0; i < count; ++i)
        {
            DrawNexionStatusCell(draw, ImVec2(startX + (cell + gap) * i, rowY), cell,
                                 cells[i].icon, cells[i].accent, cells[i].ratio, groupOpacity, scale);
        }
    }

    static float NexionVehicleRatio(int value)
    {
        if (value <= 0) return 0.0f;
        // A energia fisica do GTA costuma vir em 0..1000; blindagem personalizada em 0..100.
        const float divisor = value > 100 ? 1000.0f : 100.0f;
        const float ratio = value / divisor;
        return ratio > 1.0f ? 1.0f : ratio;
    }

    static void DrawNexionVehicleStatusRow(ImDrawList* draw, const ImVec2& display, float scale,
                                           int health, int armour, int hunger, int thirst,
                                           int vehicleEnergy, int vehicleArmour, float /*y*/)
    {
        ImVec2 groupCenter{};
        float groupSize = 0.0f;
        float groupOpacity = 1.0f;
        NexionControls::GetEditorHud(NexionControls::kEditorContextVehicle, 0,
                                     display, groupCenter, groupSize, groupOpacity);
        const float baseCell = 51.0f * scale;
        const float baseGap = 8.0f * scale;
        const float baseWidth = baseCell * 6.0f + baseGap * 5.0f;
        const float groupScale = groupSize > 0.0f ? groupSize / baseWidth : 1.0f;
        const float cell = baseCell * groupScale;
        const float gap = baseGap * groupScale;

        // Mesmo comportamento da linha a pé: o colete (escudo do jogador) só
        // aparece quando ele está com colete; sem ele, os cartões refluem e o
        // grupo continua centralizado. A blindagem do veículo (ícone de carro)
        // é independente do colete e permanece sempre visível.
        struct NexionStatusCellDef
        {
            NexionHudIcon icon;
            ImU32 accent;
            float ratio;
        };
        NexionStatusCellDef cells[6];
        int count = 0;
        cells[count++] = { NexionHudIcon::Heart, NexionColor(242, 74, 87, 255), health / 100.0f };
        if (armour > 0)
            cells[count++] = { NexionHudIcon::Shield, NexionColor(86, 145, 238, 255), armour / 100.0f };
        cells[count++] = { NexionHudIcon::Food, NexionColor(247, 177, 66, 255), hunger / 100.0f };
        cells[count++] = { NexionHudIcon::Drop, NexionColor(66, 182, 242, 255), thirst / 100.0f };
        cells[count++] = { NexionHudIcon::Bolt, NexionColor(250, 185, 54, 255), NexionVehicleRatio(vehicleEnergy) };
        cells[count++] = { NexionHudIcon::Vehicle, NexionColor(192, 202, 215, 255), NexionVehicleRatio(vehicleArmour) };

        const float rowWidth = cell * count + gap * (count - 1);
        const float startX = groupCenter.x - rowWidth * 0.5f;
        const float rowY = groupCenter.y - cell * 0.5f;
        for (int i = 0; i < count; ++i)
        {
            DrawNexionStatusCell(draw, ImVec2(startX + (cell + gap) * i, rowY), cell,
                                 cells[i].icon, cells[i].accent, cells[i].ratio, groupOpacity, scale);
        }
    }

    static void DrawNexionVehicleHud(ImDrawList* draw, const ImVec2& display, float scale,
                                     int speed, int fuel, int health, int armour, int hunger, int thirst,
                                     int vehicleEnergy, int vehicleArmour,
                                     bool engineOn, bool lightsOn, bool doorLocked)
    {
        ImVec2 panelCenter{};
        float panelWidth = 340.0f * scale;
        float panelOpacity = 1.0f;
        NexionControls::GetEditorHud(NexionControls::kEditorContextVehicle, 1, display,
                                     panelCenter, panelWidth, panelOpacity);
        if (panelWidth <= 0.0f)
        {
            panelWidth = 340.0f * scale;
            panelCenter = ImVec2(display.x - 38.0f * scale - panelWidth * 0.5f,
                                 display.y - 38.0f * scale - 124.0f * scale * 0.5f);
        }
        const float panelScale = panelWidth / 340.0f;
        const float panelHeight = 124.0f * panelScale;
        const float cellGap = 8.0f * panelScale;
        const ImVec2 panel(panelCenter.x - panelWidth * 0.5f, panelCenter.y - panelHeight * 0.5f);
        const ImVec2 panelEnd(panel.x + panelWidth, panel.y + panelHeight);

        draw->AddRectFilled(panel, panelEnd, NexionWithOpacity(NexionColor(14, 17, 22, 156), panelOpacity),
                            18.0f * panelScale);

        const ImVec2 dialCenter(panel.x + 93.0f * panelScale, panel.y + 97.0f * panelScale);
        const float dialRadius = 74.0f * panelScale;
        const float arcStart = IM_PI + 0.30f;
        const float arcEnd = 2.0f * IM_PI - 0.30f;
        const float normalisedSpeed = speed <= 0 ? 0.0f : (speed >= 240 ? 1.0f : speed / 240.0f);

        draw->PathArcTo(dialCenter, dialRadius, arcStart, arcEnd, 24);
        draw->PathStroke(NexionWithOpacity(NexionColor(226, 232, 239, 145), panelOpacity), false, 4.0f * panelScale);
        if (normalisedSpeed > 0.0f)
        {
            draw->PathArcTo(dialCenter, dialRadius, arcStart, arcStart + (arcEnd - arcStart) * normalisedSpeed, 24);
            draw->PathStroke(NexionWithOpacity(NexionColor(45, 153, 255, 255), panelOpacity), false, 4.8f * panelScale);
        }

        char speedText[8];
        snprintf(speedText, sizeof(speedText), "%03d", speed);
        DrawNexionCenteredText(draw, ImVec2(panel.x + 91.0f * panelScale, panel.y + 68.0f * panelScale),
                                speedText, 43.0f * panelScale,
                                NexionWithOpacity(NexionColor(249, 250, 252, 255), panelOpacity));
        draw->AddText(ImGui::GetFont(), 15.0f * panelScale,
                      ImVec2(panel.x + 146.0f * panelScale, panel.y + 72.0f * panelScale),
                      NexionWithOpacity(NexionColor(226, 231, 238, 235), panelOpacity), "KM/H");

        DrawNexionIcon(draw, ImVec2(panel.x + panelWidth - 34.0f * panelScale, panel.y + 30.0f * panelScale),
                       26.0f * panelScale, NexionHudIcon::Vehicle,
                       NexionWithOpacity(NexionColor(250, 250, 250, 235), panelOpacity));
        DrawNexionIcon(draw, ImVec2(panel.x + panelWidth - 72.0f * panelScale, panel.y + 28.0f * panelScale),
                       20.0f * panelScale, NexionHudIcon::Drop,
                       NexionWithOpacity(NexionColor(118, 207, 255, 255), panelOpacity));
        char fuelText[16];
        snprintf(fuelText, sizeof(fuelText), "%d%%", fuel);
        draw->AddText(ImGui::GetFont(), 17.0f * panelScale,
                      ImVec2(panel.x + panelWidth - 104.0f * panelScale, panel.y + 48.0f * panelScale),
                      NexionWithOpacity(NexionColor(245, 247, 250, 245), panelOpacity), fuelText);

        const float indicatorY = panel.y + panelHeight - 24.0f * panelScale;
        const float indicatorX = panel.x + panelWidth - 118.0f * panelScale;
        DrawNexionIcon(draw, ImVec2(indicatorX, indicatorY), 18.0f * panelScale, NexionHudIcon::Engine,
                       NexionWithOpacity(engineOn ? NexionColor(249, 185, 54, 255) : NexionColor(110, 117, 126, 255), panelOpacity));
        DrawNexionIcon(draw, ImVec2(indicatorX + 33.0f * panelScale, indicatorY), 18.0f * panelScale, NexionHudIcon::Bolt,
                       NexionWithOpacity(lightsOn ? NexionColor(187, 88, 238, 255) : NexionColor(110, 117, 126, 255), panelOpacity));
        DrawNexionIcon(draw, ImVec2(indicatorX + 66.0f * panelScale, indicatorY), 18.0f * panelScale, NexionHudIcon::Lock,
                       NexionWithOpacity(doorLocked ? NexionColor(220, 228, 237, 255) : NexionColor(110, 117, 126, 255), panelOpacity));

        DrawNexionVehicleStatusRow(draw, display, scale, health, armour, hunger, thirst,
                                   vehicleEnergy, vehicleArmour, panel.y + panelHeight + cellGap);
    }

    static void DrawNexionHud()
    {
        if (!pUI || !pGame || !pNetGame || !pNetGame->GetPlayerPool()) return;

        // O HUD so aparece com o jogador ativo (spawnado): durante a conexao,
        // carregamento ou selecao de classe, nada de minimapa, status, dinheiro
        // ou botoes na tela.
        auto* localPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
        if (!localPlayer || !localPlayer->m_bIsActive) return;

        ImGuiIO& io = ImGui::GetIO();
        if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) return;

        float scale = io.DisplaySize.x / 1920.0f;
        const float verticalScale = io.DisplaySize.y / 1080.0f;
        if (verticalScale < scale) scale = verticalScale;
        if (scale <= 0.0f) return;

        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        NexionMiniMap::Draw(draw, io.DisplaySize, scale);
        return; // protótipo: remove painéis Nexion, conserva seu radar

        // O mapa grande abre em modo limpo: o próprio minimapa já desenhou a
        // cartografia e o botão Fechar; as cápsulas e status não devem sobrepor o mapa.
        if (NexionMiniMap::IsLargeMapOpen()) return;

        const float margin = 38.0f * scale;
        // Dinheiro e todas as capsulas superiores usam a mesma altura e o mesmo raio.
        const float pillHeight = 49.0f * scale;
        const float pillGap = 9.0f * scale;

        CPlayerPed* playerPed = pGame->FindPlayerPed();
        int health = 0;
        int armour = 0;
        int speed = 0;
        int fuel = 0;
        int hunger = (int)pUI->m_hunger;
        int thirst = (int)pUI->m_thirst;
        bool inVehicle = false;

        if (playerPed)
        {
            health = (int)playerPed->GetHealth();
            armour = (int)playerPed->GetArmour();

            // GetCurrentVehicle pode manter uma referencia durante a animacao de
            // saida. IsInVehicle() e o estado real do ped e remove o painel no
            // mesmo quadro em que o jogador deixa o veiculo.
            if (playerPed->IsInVehicle())
            {
                CVehicle* vehicle = playerPed->GetCurrentVehicle();
                if (vehicle && vehicle->m_pVehicle)
                {
                    CVector moveSpeed = vehicle->m_pVehicle->GetMoveSpeed();
                    speed = (int)(sqrtf((moveSpeed.x * moveSpeed.x) + (moveSpeed.y * moveSpeed.y) +
                                       (moveSpeed.z * moveSpeed.z)) * 180.0f);
                    fuel = (int)pUI->m_fuel;
                    inVehicle = true;
                }
            }
        }

        if (health < 0) health = 0;
        if (health > 100) health = 100;
        if (armour < 0) armour = 0;
        if (armour > 100) armour = 100;
        if (hunger < 0) hunger = 0;
        if (hunger > 100) hunger = 100;
        if (thirst < 0) thirst = 0;
        if (thirst > 100) thirst = 100;
        if (speed < 0) speed = 0;
        if (speed > 999) speed = 999;
        if (fuel < 0) fuel = 0;
        if (fuel > 100) fuel = 100;

        const char* cashText = GetNexionCachedMoneyText(pGame->GetLocalMoney());

        // As moedas VIP serao conectadas ao servidor em uma etapa posterior. O
        // valor inicial seguro e zero, sem reutilizar a contagem de jogadores.
        const char* vipCoinsText = "0";

        // No topo ficam somente: localizacao, horario e moedas VIP.
        const char* locationName = GetNexionCachedLocationName();
        const float locationWidth = 210.0f * scale;
        const float timeWidth = 131.0f * scale;
        const float vipWidth = 117.0f * scale;
        const float totalWidth = locationWidth + timeWidth + vipWidth + pillGap * 2.0f;
        const ImVec2 topStart(io.DisplaySize.x - margin - totalWidth, 22.0f * scale);
        DrawNexionTopPill(draw, topStart, locationWidth, pillHeight, NexionHudIcon::Pin, locationName, scale);
        DrawNexionTopPill(draw, ImVec2(topStart.x + locationWidth + pillGap, topStart.y),
                          timeWidth, pillHeight, NexionHudIcon::Clock, GetNexionTimeText(), scale);
        DrawNexionTopPill(draw, ImVec2(topStart.x + locationWidth + timeWidth + pillGap * 2.0f, topStart.y),
                          vipWidth, pillHeight, NexionHudIcon::Coins, vipCoinsText, scale);



        // O dinheiro fica logo abaixo, sem banco nem informacoes adicionais.
        const float moneyWidth = 210.0f * scale;
        const ImVec2 moneyPos(io.DisplaySize.x - margin - moneyWidth, topStart.y + pillHeight + 12.0f * scale);
        draw->AddRectFilled(moneyPos, ImVec2(moneyPos.x + moneyWidth, moneyPos.y + 49.0f * scale),
                            NexionColor(17, 20, 25, 178), 10.0f * scale);
        DrawNexionIcon(draw, ImVec2(moneyPos.x + 21.0f * scale, moneyPos.y + 24.5f * scale),
                       22.0f * scale, NexionHudIcon::Wallet, NexionColor(244, 246, 248, 255));
        draw->AddText(ImGui::GetFont(), 19.0f * scale,
                      ImVec2(moneyPos.x + 39.0f * scale, moneyPos.y + 13.5f * scale),
                      NexionColor(250, 251, 252, 255), cashText);

        // Sem radar adicional sobre o minimapa: o HUD novo deixa esta regiao limpa.

        // A pe: os quatro status ficam lado a lado. No veiculo, a mesma linha
        // fica logo abaixo do velocimetro, e o painel some no instante da saida.
        if (inVehicle)
        {
            DrawNexionVehicleHud(draw, io.DisplaySize, scale, speed, fuel, health, armour, hunger, thirst,
                                  pUI->bHealth, pUI->bMeliage,
                                  pUI->bEngine != 0, pUI->bLights != 0, pUI->bDoor != 0);
        }
        else
        {
            const float cell = 56.0f * scale;
            DrawNexionPlayerStatusRow(draw, io.DisplaySize, scale, health, armour, hunger, thirst,
                                      io.DisplaySize.y - margin - cell);
        }

    }
}

void UI::DrawConnectionLost()
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) return;

    float scale = io.DisplaySize.x / 1920.0f;
    const float verticalScale = io.DisplaySize.y / 1080.0f;
    if (verticalScale < scale) scale = verticalScale;
    if (scale <= 0.0f) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);

    // Overlay cinza com leve gradiente vertical cobrindo a tela toda, TOTALMENTE
    // opaco: nada do GTA (menu de pausa, HUD, fade) aparece por trás dos textos.
    draw->AddRectFilledMultiColor(
        ImVec2(0.0f, 0.0f), io.DisplaySize,
        NexionColor(28, 30, 34, 255),
        NexionColor(18, 20, 24, 255),
        NexionColor(18, 20, 24, 255),
        NexionColor(28, 30, 34, 255));

    // Sem caixa ao redor do texto: ícone, título e corpo ficam soltos sobre o
    // overlay, como na referência. O botão também é só o texto (link).

    // Ícone de aviso: triângulo vermelho com contorno escuro e "!" central.
    const float iconSize = 84.0f * scale;
    const ImVec2 iconCenter(center.x, center.y - 168.0f * scale);

    // Contorno (triângulo maior por trás).
    const ImVec2 triTopO(iconCenter.x, iconCenter.y - iconSize * 0.56f);
    const ImVec2 triLeftO(iconCenter.x - iconSize * 0.62f, iconCenter.y + iconSize * 0.52f);
    const ImVec2 triRightO(iconCenter.x + iconSize * 0.62f, iconCenter.y + iconSize * 0.52f);
    draw->AddTriangleFilled(triTopO, triLeftO, triRightO, NexionColor(60, 18, 18, 255));

    // Triângulo interno (vermelho).
    const ImVec2 triTop(iconCenter.x, iconCenter.y - iconSize * 0.42f);
    const ImVec2 triLeft(iconCenter.x - iconSize * 0.47f, iconCenter.y + iconSize * 0.40f);
    const ImVec2 triRight(iconCenter.x + iconSize * 0.47f, iconCenter.y + iconSize * 0.40f);
    draw->AddTriangleFilled(triTop, triLeft, triRight, NexionColor(226, 58, 58, 255));

    // "!" no centro do triângulo.
    const char* warnText = "!";
    const float warnFont = 44.0f * scale;
    const ImVec2 warnSize = NexionTextSize(warnText, warnFont);
    draw->AddText(ImGui::GetFont(), warnFont,
                  ImVec2(iconCenter.x - warnSize.x * 0.5f, iconCenter.y - warnSize.y * 0.5f - 4.0f * scale),
                  NexionColor(255, 255, 255, 255), warnText);

    // Título.
    DrawNexionCenteredText(draw, ImVec2(center.x, center.y - 56.0f * scale),
                           "CONEXÃO PERDIDA", 38.0f * scale, NexionColor(238, 64, 64, 255));

    // Corpo do texto (3 linhas centralizadas).
    const float bodyY = center.y + 18.0f * scale;
    const float lineGap = 31.0f * scale;
    DrawNexionCenteredText(draw, ImVec2(center.x, bodyY),
                           "Sua conexão com o servidor foi", 21.0f * scale, NexionColor(226, 230, 236, 255));
    DrawNexionCenteredText(draw, ImVec2(center.x, bodyY + lineGap),
                           "encerrada inesperadamente. Reinicie o", 21.0f * scale, NexionColor(226, 230, 236, 255));
    DrawNexionCenteredText(draw, ImVec2(center.x, bodyY + lineGap * 2.0f),
                           "jogo para reconectar.", 21.0f * scale, NexionColor(226, 230, 236, 255));

    // Botão "CLIQUE AQUI PARA REINICIAR" — somente o texto (link vermelho), sem caixa.
    const char* btnText = "CLIQUE AQUI PARA REINICIAR";
    const float btnFont = 24.0f * scale;
    const ImVec2 btnSize = NexionTextSize(btnText, btnFont);
    const ImVec2 btnCenter(center.x, bodyY + lineGap * 3.0f + 32.0f * scale);
    const ImVec2 btnPadding(30.0f * scale, 20.0f * scale);
    m_connLostBtnMin = ImVec2(btnCenter.x - btnSize.x * 0.5f - btnPadding.x,
                               btnCenter.y - btnSize.y * 0.5f - btnPadding.y);
    m_connLostBtnMax = ImVec2(btnCenter.x + btnSize.x * 0.5f + btnPadding.x,
                               btnCenter.y + btnSize.y * 0.5f + btnPadding.y);

    DrawNexionCenteredText(draw, btnCenter, btnText, btnFont, NexionColor(238, 64, 64, 255));
}

void DrawNexionEditorHudPreview(ImDrawList* draw, const ImVec2& display, float scale, int context)
{
    if (!draw || display.x <= 0.0f || display.y <= 0.0f || scale <= 0.0f)
        return;

    int health = 100;
    int armour = 100;
    int speed = 0;
    int fuel = pUI ? static_cast<int>(pUI->m_fuel) : 100;
    int hunger = pUI ? static_cast<int>(pUI->m_hunger) : 100;
    int thirst = pUI ? static_cast<int>(pUI->m_thirst) : 100;
    int vehicleEnergy = 1000;
    int vehicleArmour = 100;
    bool engineOn = true;
    bool lightsOn = false;
    bool doorLocked = false;

    if (pGame)
    {
        CPlayerPed* ped = pGame->FindPlayerPed();
        if (ped)
        {
            health = std::max(0, std::min(100, static_cast<int>(ped->GetHealth())));
            armour = std::max(0, std::min(100, static_cast<int>(ped->GetArmour())));
            CVehicle* vehicle = ped->IsInVehicle() ? ped->GetCurrentVehicle() : nullptr;
            if (vehicle && vehicle->m_pVehicle)
            {
                const CVector moveSpeed = vehicle->m_pVehicle->GetMoveSpeed();
                speed = static_cast<int>(std::sqrt(moveSpeed.x * moveSpeed.x +
                                                    moveSpeed.y * moveSpeed.y +
                                                    moveSpeed.z * moveSpeed.z) * 180.0f);
            }
        }
    }

    if (context == NexionControls::kEditorContextOnFoot)
    {
        DrawNexionPlayerStatusRow(draw, display, scale, health, armour, hunger, thirst, 0.0f);
    }
    else
    {
        DrawNexionVehicleHud(draw, display, scale, speed, fuel, health, armour, hunger, thirst,
                             vehicleEnergy, vehicleArmour, engineOn, lightsOn, doorLocked);
    }
}

namespace {
    int cariocaPassengerPointer = -1;
    VEHICLEID cariocaPassengerDownVehicle = INVALID_VEHICLE_ID;
    uint32_t cariocaPassengerDownGta = 0;
    uint32_t cariocaPassengerLastTap = 0;

    static CLocalPlayer* CariocaPassengerLocal() {
        if (!pGame || !pGame->IsGameInputEnabled() || pGame->IsGamePaused() ||
            !pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED ||
            !pNetGame->GetPlayerPool() || !pNetGame->GetVehiclePool()) return nullptr;
        auto* local=pNetGame->GetPlayerPool()->GetLocalPlayer();
        if (!local || !local->m_bIsActive) return nullptr;
        auto* ped=local->GetPlayerPed();
        if (!ped || !ped->m_pPed || ped->IsDead() || ped->IsInVehicle() || ped->IsInJetpackMode()) return nullptr;
        if (ped->m_pPed->m_nPedState == PEDSTATE_ENTER_CAR ||
            ped->m_pPed->m_nPedState == PEDSTATE_CARJACK) return nullptr;
        return local;
    }
    static CVehicle* CariocaPassengerVehicle(VEHICLEID& id) {
        if (!CariocaPassengerLocal()) return nullptr;
        auto* pool=pNetGame->GetVehiclePool();
        id=pool->FindNearestToLocalPlayerPed();
        auto* v=pool->GetAt(id);
        if (!v || !v->m_pVehicle || !v->m_dwGTAId || !v->VerifyInstance() || v->m_bDoorsLocked) return nullptr;
        auto* gta=v->m_pVehicle;
        if (!(gta->fHealth>0.0f) || !(gta->GetDistanceFromLocalPlayerPed()<5.0f) ||
            (gta->m_nDoorLock!=CARLOCK_NOT_USED && gta->m_nDoorLock!=CARLOCK_UNLOCKED)) return nullptr;
        const int seats=std::min(8, static_cast<int>(gta->m_nMaxPassengers));
        if (seats<=0 || gta->m_nNumGettingIn>0) return nullptr;
        for(int i=0;i<seats;++i) if(!gta->m_apPassengers[i]) return v;
        return nullptr;
    }
    static bool CariocaPassengerRect(ImVec2& lo, ImVec2& hi) {
        const auto d=ImGui::GetIO().DisplaySize;
        if (d.x<=0.f || d.y<=0.f) return false;
        // Keep the button circular on any aspect ratio. Use native car widget
        // coordinates only when they are plausible in the current viewport.
        const float s=std::min(d.x/1920.f,d.y/1080.f);
        float r=49.f*s;
        ImVec2 c(d.x*0.85f,d.y*0.50f);
        auto* driver=CTouchInterface::m_pWidgets ? CTouchInterface::m_pWidgets[WIDGET_ENTER_CAR] : nullptr;
        if (driver) {
            const auto& rect=driver->m_RectScreen;
            const float w=std::fabs(rect.right-rect.left), h=std::fabs(rect.top-rect.bottom);
            const float cx=(rect.right+rect.left)*0.5f, cy=(rect.top+rect.bottom)*0.5f;
            if (std::isfinite(cx) && std::isfinite(cy) && cx>d.x*0.55f && cx<d.x && cy>0 && cy<d.y &&
                w>20.f*s && h>20.f*s && w<180.f*s && h<180.f*s) {
                r=std::max(35.f*s,std::min(60.f*s,std::min(w,h)*0.5f));
                c=ImVec2(std::min(rect.left,rect.right)-r-12.f*s,cy);
            }
        }
        lo=ImVec2(c.x-r,c.y-r); hi=ImVec2(c.x+r,c.y+r);
        return true;
    }
    static int cariocaLockPointer=-1;
    static VEHICLEID cariocaLockVehicle=INVALID_VEHICLE_ID;
    static uint32_t cariocaLockGta=0, cariocaLockLastTap=0;
    static CVehicle* CariocaLockTarget(VEHICLEID& id) {
        if(!CariocaPassengerLocal()) return nullptr;
        auto* pool=pNetGame->GetVehiclePool();
        id=pool->FindNearestToLocalPlayerPed();
        if(id>=MAX_VEHICLES) return nullptr;
        auto* v=pool->GetAt(id);
        if(!v || !v->m_pVehicle || !v->m_dwGTAId || !v->VerifyInstance()) return nullptr;
        if(!(v->m_pVehicle->GetDistanceFromLocalPlayerPed()<5.f)) return nullptr;
        return v;
    }
    static bool CariocaLockRect(ImVec2& a,ImVec2& b) {
        if(!CariocaPassengerRect(a,b)) return false;
        const float shift=(b.x-a.x)*1.15f;
        a.x-=shift; b.x-=shift;
        return a.x>=0.f;
    }
    static bool CariocaLockInside(int x,int y) {
        ImVec2 a,b; if(!CariocaLockRect(a,b)) return false;
        const float dx=x-(a.x+b.x)*.5f,dy=y-(a.y+b.y)*.5f,r=(b.x-a.x)*.5f;
        return dx*dx+dy*dy<=r*r;
    }
    static bool CariocaPassengerInside(float x,float y) {
        ImVec2 a,b; return CariocaPassengerRect(a,b) && x>=a.x && x<=b.x && y>=a.y && y<=b.y;
    }
}

bool UI::HandleCariocaPassengerTouch(int type,int pointer,int x,int y) {
    if (pointer<0 || pointer>=16) return false;
    const bool lockAllowed=visible() && !IsConnectionLost() &&
        !(settingsmenu() && settingsmenu()->open()) && !(keyboard() && keyboard()->visible()) &&
        !(dialog() && dialog()->visible()) && !NexionDeath::IsPlayerDead() && !NexionMiniMap::IsLargeMapOpen();
    if(cariocaLockPointer==pointer) {
        if(type==1) {
            cariocaLockPointer=-1;
            VEHICLEID id=INVALID_VEHICLE_ID;
            auto* v=lockAllowed && CariocaLockInside(x,y)?CariocaLockTarget(id):nullptr;
            const uint32_t now=GetTickCount();
            if(v && id==cariocaLockVehicle && v->m_dwGTAId==cariocaLockGta &&
               (!cariocaLockLastTap || now-cariocaLockLastTap>=750u)) {
                char cmd[48]; std::snprintf(cmd,sizeof cmd,"/seguro %u",unsigned(id));
                pNetGame->SendChatCommand(cmd); cariocaLockLastTap=now;
            }
        } else if(!lockAllowed || (type==3 && !CariocaLockInside(x,y))) cariocaLockPointer=-1;
        return true;
    }
    if(type==2 && cariocaLockPointer==-1 && lockAllowed && CariocaLockInside(x,y)) {
        VEHICLEID id=INVALID_VEHICLE_ID;
        auto* v=CariocaLockTarget(id);
        if(v) { cariocaLockPointer=pointer; cariocaLockVehicle=id; cariocaLockGta=v->m_dwGTAId; return true; }
    }
    if (cariocaPassengerPointer==pointer && type==1) {
        cariocaPassengerPointer=-1;
        if (!CariocaPassengerInside(x,y) || !visible() || IsConnectionLost() ||
            (settingsmenu() && settingsmenu()->open()) || (keyboard() && keyboard()->visible()) ||
            (dialog() && dialog()->visible()) || NexionDeath::IsPlayerDead() || NexionMiniMap::IsLargeMapOpen()) return true;
        const uint32_t now=GetTickCount();
        if (cariocaPassengerLastTap && now-cariocaPassengerLastTap<1800u) return true;
        VEHICLEID id=INVALID_VEHICLE_ID;
        auto* local=CariocaPassengerLocal();
        auto* v=CariocaPassengerVehicle(id);
        if (local && v && v->VerifyInstance() && id==cariocaPassengerDownVehicle && v->m_dwGTAId==cariocaPassengerDownGta) {
            cariocaPassengerLastTap=now;
            local->GetPlayerPed()->EnterVehicle(v->m_dwGTAId,true);
            local->SendEnterVehicleNotification(id,true);
        }
        return true;
    }
    if (cariocaPassengerPointer==pointer && type==3) return true;
    if (type!=2 || cariocaPassengerPointer!=-1 || !visible() || IsConnectionLost() ||
        (settingsmenu() && settingsmenu()->open()) || (keyboard() && keyboard()->visible()) ||
        (dialog() && dialog()->visible()) || NexionDeath::IsPlayerDead() || NexionMiniMap::IsLargeMapOpen() ||
        !CariocaPassengerInside(x,y)) return false;
    VEHICLEID id=INVALID_VEHICLE_ID;
    auto* target=CariocaPassengerVehicle(id);
    if (!target) return false;
    cariocaPassengerDownVehicle=id;
    cariocaPassengerDownGta=target->m_dwGTAId;
    cariocaPassengerPointer=pointer;
    return true;
}

namespace {
    std::atomic<int> cariocaVoicePointer{-1};
    RwRaster* cariocaMicBase = nullptr;
    RwRaster* cariocaMicMask = nullptr;
    RwRaster* cbHudMark = nullptr;
    bool cbHudMarkTried=false;
    bool cariocaMicTried = false;
    static RwRaster* CariocaMicRaster(bool mask) {
        constexpr int n=128;
        RwImage* image=RwImageCreate(n,n,32);
        if (!image || !RwImageAllocatePixels(image) || !image->cpPixels) {
            if (image) RwImageDestroy(image);
            return nullptr;
        }
        for (int y=0;y<n;++y) {
            auto* dst=image->cpPixels+y*image->stride;
            const auto* src=CariocaMicPixels+y*n*4;
            if (!mask) std::memcpy(dst,src,n*4);
            else for(int x=0;x<n;++x) {
                // Only the original white glyph receives animated colour.
                const unsigned lum=std::min(src[x*4],std::min(src[x*4+1],src[x*4+2]));
                const int alpha=std::max(0,std::min(255,(int(lum)-160)*255/80));
                dst[x*4]=dst[x*4+1]=dst[x*4+2]=255;
                dst[x*4+3]=static_cast<unsigned char>(alpha*src[x*4+3]/255);
            }
        }
        RwRaster* raster=RwRasterCreate(n,n,32,rwRASTERFORMAT8888|rwRASTERTYPETEXTURE);
        if (!raster || !RwRasterSetFromImage(raster,image)) {
            if(raster && RwRasterDestroy) RwRasterDestroy(raster);
            raster=nullptr;
        }
        RwImageDestroy(image);
        return raster;
    }
    static RwRaster* CariocaHudMark() {
        if(cbHudMarkTried) return cbHudMark;
        cbHudMarkTried=true;
        if(!RwImageCreate || !RwImageAllocatePixels || !RwImageDestroy || !RwRasterCreate || !RwRasterSetFromImage || !RwRasterDestroy) return nullptr;
        auto* image=RwImageCreate(64,64,32);
        if(!image) return nullptr;
        if(!RwImageAllocatePixels(image) || !image->cpPixels || image->stride<256) { RwImageDestroy(image); return nullptr; }
        for(int y=0;y<64;++y) std::memcpy(image->cpPixels+y*image->stride,kCariocaReticleRgba+y*256,256);
        auto* r=RwRasterCreate(64,64,32,rwRASTERFORMAT8888|rwRASTERTYPETEXTURE);
        if(r && !RwRasterSetFromImage(r,image)) { RwRasterDestroy(r); r=nullptr; }
        RwImageDestroy(image); cbHudMark=r; return r;
    }
    static void CariocaMicFree() {
        if(cbHudMark && RwRasterDestroy) RwRasterDestroy(cbHudMark);
        cbHudMark=nullptr; cbHudMarkTried=false;
        if(RwRasterDestroy) {
            if(cariocaMicBase) RwRasterDestroy(cariocaMicBase);
            if(cariocaMicMask) RwRasterDestroy(cariocaMicMask);
        }
        cariocaMicBase=cariocaMicMask=nullptr; cariocaMicTried=false;
    }
    static bool CariocaMicRect(ImVec2& a,ImVec2& b) {
        const auto d=ImGui::GetIO().DisplaySize;
        if(d.x<=0 || d.y<=0) return false;
        const float r=50.f*std::min(d.x/1920.f,d.y/1080.f);
        const ImVec2 c(d.x*0.16f,d.y*0.61f);
        a=ImVec2(c.x-r,c.y-r); b=ImVec2(c.x+r,c.y+r); return true;
    }
    static bool CariocaMicInside(int x,int y) {
        ImVec2 a,b;
        if(!CariocaMicRect(a,b)) return false;
        const float r=(b.x-a.x)*.5f, dx=x-(a.x+b.x)*.5f,dy=y-(a.y+b.y)*.5f;
        return dx*dx+dy*dy<=r*r;
    }
    static void DrawCariocaMic() {
        ImVec2 a,b;
        if(!CariocaMicRect(a,b)) return;
        if(!cariocaMicTried) {
            cariocaMicTried=true;
            cariocaMicBase=CariocaMicRaster(false); cariocaMicMask=CariocaMicRaster(true);
        }
        if(!cariocaMicBase || !cariocaMicMask) return;
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddImage((ImTextureID)cariocaMicBase,a,b);
        if(const char* label=Plugin::CariocaVoiceStatus()) {
            const ImVec2 t=ImGui::CalcTextSize(label);
            draw->AddText(ImVec2((a.x+b.x-t.x)*.5f,b.y+3.f),IM_COL32(255,225,130,255),label);
        }
        if(Plugin::CariocaVoiceTransmitting()) {
            const float f=.5f+.5f*std::sin(ImGui::GetTime()*4.0);
            draw->AddImage((ImTextureID)cariocaMicMask,a,b,ImVec2(0,0),ImVec2(1,1),
                IM_COL32(35+int(60*f),210+int(45*f),65+int(50*f),255));
        }
    }
}

bool UI::CariocaVoiceAllowed() {
    return visible() && !IsConnectionLost() && pGame && pGame->IsGameInputEnabled() && !pGame->IsGamePaused() &&
        pNetGame && pNetGame->GetGameState()==GAMESTATE_CONNECTED && pNetGame->GetPlayerPool() &&
        pNetGame->GetPlayerPool()->GetLocalPlayer() && pNetGame->GetPlayerPool()->GetLocalPlayer()->m_bIsActive &&
        pSettings && pSettings->Get().bVoiceChatEnable && !NexionDeath::IsPlayerDead() && !NexionMiniMap::IsLargeMapOpen() &&
        !(settingsmenu() && settingsmenu()->open()) && !(keyboard() && keyboard()->visible()) &&
        !(dialog() && dialog()->visible()) && !(playertablist() && playertablist()->visible()) &&
        !(pNetGame->GetTextDrawPool() && pNetGame->GetTextDrawPool()->GetState());
}
void UI::CancelCariocaVoice() { cariocaVoicePointer.store(-1); }
bool UI::CariocaVoiceHeld() {
    if(!CariocaVoiceAllowed()) CancelCariocaVoice();
    return cariocaVoicePointer.load()>=0;
}
bool UI::HandleCariocaVoiceTouch(int type,int pointer,int x,int y) {
    if(pointer<0 || pointer>=16) return false;
    if(cariocaVoicePointer.load()==pointer) {
        if(type==1 || !CariocaVoiceAllowed() || (type==3 && !CariocaMicInside(x,y))) CancelCariocaVoice();
        return true;
    }
    if(type!=2 || cariocaVoicePointer.load()!=-1 || !CariocaVoiceAllowed() ||
       !CariocaMicInside(x,y) || !cariocaMicBase || !cariocaMicMask) return false;
    if(!Plugin::CariocaVoicePermitted()) { Plugin::CariocaRequestVoicePermission(); return true; }
    cariocaVoicePointer.store(pointer);
    return true;
}

void UI::drawList()
{
    const bool showImperio = visible() && !m_bConnectionLost &&
            !(m_settingsMenu && m_settingsMenu->open()) && !NexionDeath::IsPlayerDead() &&
            !NexionMiniMap::IsLargeMapOpen() && pNetGame && pNetGame->GetPlayerPool() &&
            pNetGame->GetPlayerPool()->GetLocalPlayer() && pNetGame->GetPlayerPool()->GetLocalPlayer()->m_bIsActive;
    if (pJavaWrapper) pJavaWrapper->SetImperioHudVisible(showImperio);
    if (!showImperio || (m_keyboard && m_keyboard->visible()) || (m_dialog && m_dialog->visible()))
        cariocaPassengerPointer=-1;
    if (!visible()) return;

    // A tela de conexão perdida é a camada mais externa: cobre menu, HUD e tudo mais.
    if (m_bConnectionLost)
    {
        NexionControls::Reset();
        DrawConnectionLost();
        return;
    }

    // O menu de configurações é uma camada limpa: enquanto estiver aberto,
    // não desenhamos HUD, minimapa, chat, etiquetas, bolhas nem os widgets comuns.
    // Somente o cenário do GTA e o próprio menu permanecem visíveis.
    if (m_settingsMenu && m_settingsMenu->open())
    {
        m_settingsMenu->draw(renderer());
        return;
    }

    /*Label* label;
    label = new Label("1.0.11", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    label->setPosition(ImVec2(0.0, 0.0));
    this->addChild(label);*/

    DrawNexionHud();
    renderDebug();

    // A tela de morte é a camada mais externa do jogo ativo: cobre HUD, minimapa
    // e widgets enquanto o jogador está caído, e nada mais recebe desenho/toque.
    if (NexionDeath::IsPlayerDead())
    {
        ImGuiIO& io = ImGui::GetIO();
        if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f)
            NexionDeath::Draw(ImGui::GetBackgroundDrawList(), io.DisplaySize);
        return;
    }

    // Mantém a visualização do mapa grande totalmente livre de tags, bolhas,
    // controles e demais widgets do HUD.
    if (NexionMiniMap::IsLargeMapOpen()) return;

    if (pPlayerTags) pPlayerTags->Render(renderer());
    if (pNetGame && pNetGame->GetTextLabelPool()) pNetGame->GetTextLabelPool()->Render(renderer());
    if (pNetGame && pNetGame->GetPlayerBubblePool()) pNetGame->GetPlayerBubblePool()->Render(renderer());

    if (showImperio && !(m_keyboard && m_keyboard->visible()) && !(m_dialog && m_dialog->visible())) {
        VEHICLEID id=INVALID_VEHICLE_ID;
        ImVec2 a,b;
        if (CariocaPassengerVehicle(id) && CariocaPassengerRect(a,b)) {
            auto* draw=ImGui::GetForegroundDrawList();
            const float r=(b.y-a.y)*0.5f;
            const ImVec2 c((a.x+b.x)*0.5f,(a.y+b.y)*0.5f);
            const ImU32 bg=IM_COL32(10,10,10,180), fg=IM_COL32(255,255,255,255);
            draw->AddCircleFilled(c,r,bg,32);
            auto pt=[&](float x,float y) { return ImVec2(c.x+x*r,c.y+y*r); };
            // White car-door silhouette based on the supplied UI reference.
            const ImVec2 body[]={pt(-0.48f,-0.52f),pt(0.10f,-0.52f),pt(0.55f,-0.04f),pt(0.38f,0.52f),pt(-0.48f,0.52f)};
            draw->AddConvexPolyFilled(body,5,fg);
            const ImVec2 window[]={pt(-0.36f,-0.39f),pt(0.03f,-0.39f),pt(0.37f,-0.06f),pt(-0.36f,-0.06f)};
            draw->AddConvexPolyFilled(window,4,IM_COL32(24,24,24,255));
            draw->AddRectFilled(pt(0.09f,0.09f),pt(0.34f,0.18f),IM_COL32(24,24,24,255),r*0.045f);
        }
    }
    if (showImperio && !(m_keyboard && m_keyboard->visible()) && !(m_dialog && m_dialog->visible())) {
        VEHICLEID lockId=INVALID_VEHICLE_ID;
        ImVec2 a,b;
        auto* vehicle=CariocaLockTarget(lockId);
        if(vehicle && CariocaLockRect(a,b)) {
            auto* draw=ImGui::GetForegroundDrawList();
            const float r=(b.x-a.x)*.5f;
            const ImVec2 c((a.x+b.x)*.5f,(a.y+b.y)*.5f);
            const ImU32 white=IM_COL32(255,255,255,255),dark=IM_COL32(15,15,15,255);
            auto pt=[&](float x,float y){return ImVec2(c.x+x*r,c.y+y*r);};
            draw->AddCircleFilled(c,r,IM_COL32(10,10,10,180),32);
            draw->AddCircle(pt(0,-.2f),.29f*r,white,24,.10f*r);
            draw->AddRectFilled(pt(-.42f,-.12f),pt(.42f,.48f),white,.10f*r);
            draw->AddCircleFilled(pt(0,.12f),.09f*r,dark,16);
            draw->AddTriangleFilled(pt(0,.12f),pt(-.07f,.35f),pt(.07f,.35f),dark);
        } else cariocaLockPointer=-1;
    } else cariocaLockPointer=-1;
    if(showImperio && pGame && !pGame->IsGamePaused() && pGame->IsGameInputEnabled() &&
       !(m_keyboard && m_keyboard->visible()) && !(m_dialog && m_dialog->visible()) &&
       !(settingsmenu() && settingsmenu()->open()) && !NexionDeath::IsPlayerDead() && !NexionMiniMap::IsLargeMapOpen() &&
       pNetGame && pNetGame->GetGameState()==GAMESTATE_CONNECTED &&
       (NexionControls::Enabled()
           ? (NexionControls::ActionHeld(1) || (GetNexionTargetingMode()==0 && NexionControls::ActionHeld(0)))
           : (LocalPlayerKeys.bKeys[ePadKeys::KEY_HANDBRAKE] ||
              (GetNexionTargetingMode()==0 && LocalPlayerKeys.bKeys[ePadKeys::KEY_FIRE])))) {
        auto* ped=pGame->FindPlayerPed();
        const auto* weapon=(ped && ped->m_pPed && !ped->IsInVehicle()) ? ped->GetCurrentWeaponSlot() : nullptr;
        if(weapon && weapon->dwType>=WEAPON_PISTOL && weapon->dwType<=WEAPON_MINIGUN) {
            auto d=ImGui::GetIO().DisplaySize;
            const float u=std::min(d.x/1920.f,d.y/1080.f);
            if(u>0.f) {
                const ImVec2 c(d.x * 0.50f, d.y * 0.50f);
                auto* fg = ImGui::GetForegroundDrawList();
                if(auto* mark=CariocaHudMark()) {
                    const float r=24.f*u;
                    fg->AddImage((ImTextureID)mark,ImVec2(c.x-r,c.y-r),ImVec2(c.x+r,c.y+r));
                }
                const float dotR = std::max(2.0f, 2.5f * u);
                fg->AddCircleFilled(c, dotR + 1.2f, IM_COL32(0, 0, 0, 215), 12);
                fg->AddCircleFilled(c, dotR, IM_COL32(255, 255, 255, 250), 12);
            }
        }
    }
    if(CariocaVoiceAllowed()) DrawCariocaMic();
    else CancelCariocaVoice();
    // Renderiza todos os widgets filhos (ButtonPanel com os 3 botoes, chat, etc).
    draw(renderer());
}

void UI::touchEvent(const ImVec2& pos, TouchType type)
{
    if(!visible()) return;
    /*
        ? ??????? ??????????
        1 - ??????????
        2 - ??????
        3 - ???
    */

    // A tela de conexão perdida é modal: o toque só serve para acionar o botão
    // de reiniciar, e nada mais (nem o GTA) recebe o evento.
    if (m_bConnectionLost)
    {
        NexionControls::Reset();
        if (type == TouchType::push)
        {
            if (pos.x >= m_connLostBtnMin.x && pos.x <= m_connLostBtnMax.x &&
                pos.y >= m_connLostBtnMin.y && pos.y <= m_connLostBtnMax.y)
            {
                RestartConnectionAfterLoss();
            }
        }
        return;
    }

    // O menu é modal: qualquer toque é dele enquanto estiver aberto.
    if (m_settingsMenu && m_settingsMenu->open())
    {
        m_settingsMenu->touchEvent(pos, type);
        return;
    }

    if (m_keyboard->visible() && m_keyboard->contains(pos))
    {
        m_keyboard->touchEvent(pos, type);
        return;
    }

    if (m_dialog->visible() && m_dialog->contains(pos))
    {
        m_dialog->touchEvent(pos, type);
        return;
    }

    Widget::touchEvent(pos, type);
}

enum eTouchType
{
    TOUCH_POP = 1,
    TOUCH_PUSH = 2,
    TOUCH_MOVE = 3
};

bool UI::OnTouchEvent(int type, bool multi, int x, int y)
{
    ImGuiIO& io = ImGui::GetIO();

    /*
    switch (type)
    {
    case 1://TOUCH_PUSH:
        io.MousePos = ImVec2(x, y);
        io.MouseDown[0] = true;
        MyLog2("TOUCH_PUSH");
        break;

    case 2://TOUCH_POP:
        io.MouseDown[0] = false;
        m_bNeedClearMousePos = true;
        MyLog2("TOUCH_POP");
        break;

    case 3://TOUCH_MOVE:
        io.MousePos = ImVec2(x, y);
        MyLog2("TOUCH_MOVE");
        break;
    }*/
    VoiceButton* vbutton = pUI->voicebutton();
    switch (type)
    {
        case TOUCH_PUSH:
            io.MousePos = ImVec2(x, y);
            io.MouseDown[0] = true;
            break;

        case TOUCH_POP:
            io.MouseDown[0] = false;
            m_bNeedClearMousePos = true;
            break;

        case TOUCH_MOVE:
            io.MousePos = ImVec2(x, y);
            //if (vbutton->countdown > 50) vbutton->countdown = 20;
            break;
    }

    return true;
}

#include "../settings.h"
extern CSettings* pSettings;
void UI::renderDebug()
{
    if (pSettings == nullptr || !pSettings->Get().iFPSCounter)
    {
        label->setText("");
        return;
    }

    char fpsText[24]{};
    static float fps = 0.0f;
    static auto lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
    if (CTimer::m_snTimeInMillisecondsNonClipped - lastTick > 500)
    {
        lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
        fps = std::max(0.0f, CTimer::game_FPS);
    }

    std::snprintf(fpsText, sizeof(fpsText), "FPS: %.0f", fps);
    label->setText(fpsText);
    label->setPosition(ImVec2(pUI->ScaleX(40.0f),
                              pUI->ScaleY(1080.0f - UISettings::fontSize() * 5)));

    // Textos de arquitetura, memória e posição foram removidos intencionalmente.
    // Otimizacao: label2-8 removidos — nao eram usados.
}


void UI::PushToBufferedQueueTextDrawPressed(uint16_t textdrawId)
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = m_BufferedCommandTextdraws.WriteLock();

    pCmd->textdrawId = textdrawId;

    m_BufferedCommandTextdraws.WriteUnlock();
}

void UI::ProcessPushedTextdraws()
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = nullptr;
    while (pCmd = m_BufferedCommandTextdraws.ReadLock())
    {
        RakNet::BitStream bs;
        bs.Write(pCmd->textdrawId);
        pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false, UNASSIGNED_NETWORK_ID, 0);
        m_BufferedCommandTextdraws.ReadUnlock();
    }
}
