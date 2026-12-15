#include "CrossHair.h"
#include "common.h"
#include "../main.h"
#include "playerped.h"
#include "net/netgame.h"
#include "game.h"
#include "sprite2d.h"
#include "Camera.h"

extern CNetGame *pNetGame;

void CCrossHair::Init()
{
    // No longer need to load a texture.
}

void CCrossHair::Render()
{
    if(!pNetGame || !pNetGame->GetPlayerPool() || !pNetGame->GetPlayerPool()->GetLocalPlayer())
        return;

    auto pPed = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed();
    if (!pPed) return;

    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));
    int iCamState = TheCamera.m_aCams[TheCamera.m_nActiveCam].m_nMode;
    int currentWeapon = pPed->GetCurrentWeapon();

    // WEAPONTYPE_SNIPERRIFLE, WEAPONTYPE_COUNTRYRIFLE
    if (currentWeapon == 34 || currentWeapon == 33)
    {
        // Only draw the dot when the camera is in sniper mode.
        if (iCamState == 4) // MODE_SNIPER
        {
            float fScreenX = RsGlobal->maximumWidth * 0.5f;
            float fScreenY = RsGlobal->maximumHeight * 0.5f;
            float fDotSize = 2.2f;
            float fBorder = 1.4f;

            CRect borderRect(fScreenX - (fDotSize + fBorder), fScreenY - (fDotSize + fBorder),
                             fScreenX + (fDotSize + fBorder), fScreenY + (fDotSize + fBorder));
            CRect innerRect(fScreenX - fDotSize, fScreenY - fDotSize,
                            fScreenX + fDotSize, fScreenY + fDotSize);

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RWRSTATE(NULL));
            CSprite2d::DrawRect(borderRect, CRGBA(0, 0, 0, 220));
            CSprite2d::DrawRect(innerRect, CRGBA(255, 255, 255, 255));
        }
    }
}
