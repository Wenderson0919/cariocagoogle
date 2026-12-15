#include "fps_manager.h"
#include "../main.h"

uint8_t FPSManager::targetFPS = 60;
bool FPSManager::initialized = false;

void FPSManager::Initialize() {
    if (!initialized) {
        SetFPS(60);
        initialized = true;
    }
}

void FPSManager::SetFPS(uint8_t fps) {
    if (fps < 30) fps = 30;
    if (fps > 120) fps = 120;
    if (targetFPS != fps || !initialized) {
        targetFPS = fps;
        ForceUpdate();
    }
}

void FPSManager::Update() {
    // Evita reescrever memória executável (mprotect) a cada poucos frames
    if (!initialized) {
        Initialize();
    }
}

void FPSManager::ForceUpdate() {
    // Ajuste direto da taxa de quadros usando a função ApplyFPSPatch
    extern void ApplyFPSPatch(uint8_t fps);
    ApplyFPSPatch(targetFPS);
}