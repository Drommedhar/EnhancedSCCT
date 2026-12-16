#pragma once
#include "game_ui.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_opsat.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_protocol.h"

namespace GameUI {
uint32_t OpsatPage();
bool OpsatHover(uint8_t* stack,uint8_t* event);
void TerminalSpeech(ee::gameui::menu::Page&,uint8_t*);
bool OpsatSnapshot(ee::gameui::menu::Page&,uint8_t*,uint8_t*);
bool DeviceSnapshot(ee::gameui::menu::Page&,ee_ui_layer&,uint8_t*);
KeyResult OpsatClick(const ee::gameui::menu::Page&,uint8_t*,ee::gameui::menu::Point);
}
