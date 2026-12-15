//
// Created by admin on 17.08.2023.
//

#include "editobject.h"
#include <jni.h>
#include "main.h"

#include "../game/game.h"
#include "net/netgame.h"
#include "gui/gui.h"
#include "jniutil.h"

extern CJavaWrapper *pJavaWrapper;
extern UI *pUI;
extern CNetGame *pNetGame;

static CPlayerPed* EditPed() {
    if (!pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !pNetGame->GetPlayerPool()) return nullptr;
    auto local=pNetGame->GetPlayerPool()->GetLocalPlayer(); return local ? local->GetPlayerPed() : nullptr;
}
static void EndEdit() {
    CObjectEditor::bIsToggle=false; CObjectEditor::iEditedId=INVALID_EDITED_SLOT;
    CObjectEditor::editType=CObjectEditor::TYPE_NONE; CObjectEditor::time=0;
    if (pJavaWrapper) pJavaWrapper->HideEditObject();
}
static CObject* EditedWorldObject(int slot) {
    if (slot<0 || slot>=MAX_OBJECTS || !pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !pNetGame->GetObjectPool()) return nullptr;
    auto obj=pNetGame->GetObjectPool()->GetAt(slot); return obj && obj->m_pEntity ? obj : nullptr;
}
static void FinishEdit(bool save) {
    if (!CObjectEditor::bIsToggle) return;
    int slot=CObjectEditor::iEditedId;
    if (CObjectEditor::editType==CObjectEditor::TYPE_PLAYER_ATTACH) {
        auto ped=EditPed(); auto attach=ped && slot>=0 && slot<10 ? ped->GetAttachedObject(slot) : nullptr;
        if (attach) CObjectEditor::SendOnEditAttach(save?1:0,slot,attach->dwModelId,attach->dwSampBone,attach->vecOffset,attach->vecRotation,attach->vecScale);
    } else if (CObjectEditor::editType==CObjectEditor::TYPE_OBJECT) {
        auto obj=EditedWorldObject(slot);
        if (obj && pNetGame->GetRakClient()) {
            auto pos=obj->m_pEntity->GetMatrix().ToRwMatrix().pos; CVector rot; obj->GetRotation(&rot.x,&rot.y,&rot.z);
            RakNet::BitStream bs; bs.Write((bool)CObjectEditor::bPlayerObj); bs.Write((uint16_t)slot); bs.Write((uint32_t)(save?1:0));
            bs.Write((float)pos.x); bs.Write((float)pos.y); bs.Write((float)pos.z); bs.Write((float)rot.x); bs.Write((float)rot.y); bs.Write((float)rot.z);
            pNetGame->GetRakClient()->RPC(&RPC_EditObject,&bs,HIGH_PRIORITY,RELIABLE,0,false,UNASSIGNED_NETWORK_ID,nullptr);
        }
    }
    EndEdit();
}

void CObjectEditor::startEditPlayerAttach(int slot)
{
    auto ped=EditPed();
    if(!ped || slot<0 || slot>=10 || !ped->GetAttachedObject(slot)){
        if(pUI) pUI->chat()->addDebugMessage("Invalid attach slot %d", slot);
        return;
    }
    CObjectEditor::iEditedId = slot;
    CObjectEditor::editType = TYPE_PLAYER_ATTACH;
    CObjectEditor::time = GetTickCount();

    CObjectEditor::showGui();
}

void CObjectEditor::startEditObject(uint16_t objectId)
{
    auto pObject = EditedWorldObject(objectId);
    if(!pObject) {
        if(pUI) pUI->chat()->addDebugMessage("Invalid object id %d", objectId);
        return;
    }
    CObjectEditor::iEditedId = objectId;

    CObjectEditor::editType = TYPE_OBJECT;

    CObjectEditor::time = GetTickCount();

    CObjectEditor::showGui();
}

void CObjectEditor::showGui() {
    if (!pJavaWrapper) { EndEdit(); return; }
    pJavaWrapper->ShowEditObject();

    bIsToggle = true;
}


extern "C"
JNIEXPORT void JNICALL
Java_com_nexion_online_ui_AttachEdit_Exit(JNIEnv *env, jobject thiz) { FinishEdit(false); }

void CObjectEditor::SendOnEditAttach(int response, int index, int modelid, int bone, CVector offset, CVector rot, CVector scale){

    if (!pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !pNetGame->GetRakClient() || index<0 || index>=10) return;
    RakNet::BitStream bsSend;

    bsSend.Write((uint32_t)response);
    bsSend.Write((uint32_t)index);
    bsSend.Write((uint32_t)modelid);
    bsSend.Write((uint32_t)bone);
    bsSend.Write(offset);
    bsSend.Write(rot);
    bsSend.Write(scale);
    bsSend.Write((uint32_t)0);
    bsSend.Write((uint32_t)0);

    pNetGame->GetRakClient()->RPC(&RPC_EditAttachedObject, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
}
extern "C"
JNIEXPORT void JNICALL
Java_com_nexion_online_ui_AttachEdit_AttachClick(JNIEnv *env, jobject thiz, jint button_type,
                                                  jboolean button_id) {

    if(!CObjectEditor::bIsToggle || button_type<0 || button_type>6) return;
    int slot=CObjectEditor::iEditedId;
    auto ped=EditPed();
    auto attach=ped && slot>=0 && slot<10 ? ped->GetAttachedObject(slot) : nullptr;
    CObject* pObject=nullptr;
    if(CObjectEditor::editType==CObjectEditor::TYPE_PLAYER_ATTACH) { if(!attach){EndEdit();return;} }
    else if(CObjectEditor::editType==CObjectEditor::TYPE_OBJECT) { pObject=EditedWorldObject(slot); if(!pObject){EndEdit();return;} }
    else { EndEdit(); return; }

    if(button_type == 0) { // direita/esquerda
        float value = (button_id)?(0.006f):(-0.006f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecOffset.z += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            RwMatrix matrix = pObject->m_pEntity->GetMatrix().ToRwMatrix();
            auto pos = matrix.pos;
            pos.x += value;

            pObject->m_pEntity->SetPosn(pos.x, pos.y, pos.z);
            pObject->m_pEntity->UpdateRW();
            pObject->m_pEntity->UpdateRwFrame();
        }
    }

    if(button_type == 1) { // cima/baixo
        float value = (button_id)?(0.006f):(-0.006f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecOffset.x += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            RwMatrix matrix = pObject->m_pEntity->GetMatrix().ToRwMatrix();
            auto pos = matrix.pos;
            pos.z += value;

            pObject->m_pEntity->SetPosn(pos.x, pos.y, pos.z);
            pObject->m_pEntity->UpdateRW();
            pObject->m_pEntity->UpdateRwFrame();
        }
    }
    if(button_type == 2) { // y
        float value = (button_id)?(0.006f):(-0.006f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecOffset.y += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            RwMatrix matrix = pObject->m_pEntity->GetMatrix().ToRwMatrix();
            auto pos = matrix.pos;
            pos.y += value;

            pObject->m_pEntity->SetPosn(pos.x, pos.y, pos.z);
            pObject->m_pEntity->UpdateRW();
            pObject->m_pEntity->UpdateRwFrame();
        }
    }
    if(button_type == 3) { // scale
        float value = (button_id)?(0.006f):(-0.006f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecScale.x += value;
            attach->vecScale.y += value;
            attach->vecScale.z += value;
        }
    }
    if(button_type == 4) { // rot x
        float value = (button_id)?(0.1f):(-0.1f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecRotation.x += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            float x, y, z;
            pObject->GetRotation(&x, &y, &z);
            x += value;

            if(pObject)
                pObject->InstantRotate(x, y, z);
        }
    }
    if(button_type == 5) { // rot y
        float value = (button_id)?(0.1f):(-0.1f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecRotation.y += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            float x, y, z;
            pObject->GetRotation(&x, &y, &z);
            y += value;

            if(pObject)
                pObject->InstantRotate(x, y, z);
        }
    }
    if(button_type == 6) { // rot z
        float value = (button_id)?(1.0f):(-1.0f);

        if(CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            attach->vecRotation.z += value;
        }
        if(CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {

            float x, y, z;
            pObject->GetRotation(&x, &y, &z);
            z += value;

            if(pObject)
                pObject->InstantRotate(x, y, z);
        }
    }

    if(GetTickCount() - CObjectEditor::time > 250) {
        CObjectEditor::time = GetTickCount();

        if (CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH) {
            CObjectEditor::SendOnEditAttach(
                    2,
                    slot,
                    attach->dwModelId,
                    attach->dwSampBone,
                    attach->vecOffset,
                    attach->vecRotation,
                    attach->vecScale
            );
        }
        if (CObjectEditor::editType == CObjectEditor::TYPE_OBJECT) {
            auto pObject = EditedWorldObject(slot);
            if (!pObject || !pNetGame->GetRakClient()) { EndEdit(); return; }

            RwMatrix matrix4X4 = pObject->m_pEntity->GetMatrix().ToRwMatrix();
            auto pos = matrix4X4.pos;
            CVector rot;
            pObject->GetRotation(&rot.x, &rot.y, &rot.z);

            RakNet::BitStream bsSend;

            bsSend.Write((bool) CObjectEditor::bPlayerObj);
            bsSend.Write((uint16_t) CObjectEditor::iEditedId);
            bsSend.Write((uint32_t) 2);
            bsSend.Write((float) pos.x);
            bsSend.Write((float) pos.y);
            bsSend.Write((float) pos.z);
            bsSend.Write((float) rot.x);
            bsSend.Write((float) rot.y);
            bsSend.Write((float) rot.z);

            pNetGame->GetRakClient()->RPC(&RPC_EditObject, &bsSend, HIGH_PRIORITY, RELIABLE, 0,
                                          false, UNASSIGNED_NETWORK_ID, nullptr);
        }
    }
}
extern "C"
JNIEXPORT void JNICALL
Java_com_nexion_online_ui_AttachEdit_Save(JNIEnv *env, jobject thiz) { FinishEdit(true); }
