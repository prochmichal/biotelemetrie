// =====================================================================
//  apps.h – seznam aplikací (instance jsou v app_*.cpp)
// =====================================================================
#pragma once
#include "core.h"

extern App &A_PPG;       // Srdeční tep (PPG)
extern App &A_EKG;       // EKG
extern App &A_EMG;       // EMG – svaly
extern App &A_MOTION;    // Pohyb (MPU6050)
extern App &A_TOUCH;     // Kapacitní dotyk
extern App &A_SCOPE;     // Osciloskop + generátor
extern App &A_LOGIC;     // Logický vstup + PWM
extern App &A_GAMES;     // Hry (10 her)
extern App &A_GAME;      // Hra Průlet
void gamesDebugStart(int i);   // ladicí konzole: spustí hru s id i (0..15)
extern App &A_REACT;     // Reakční test
extern App &A_LIGHTS;    // Světelná show
extern App &A_MUSIC;     // Hudba / theremin
extern App &A_HAPTIC;    // Haptika (vibrace, PWM)
extern App &A_TELE;      // WiFi telemetrie
extern App &A_SETTINGS;  // Nastavení
extern App &A_ABOUT;     // O desce
