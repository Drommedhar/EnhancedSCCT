#pragma once
#include "ee_gameui_menu.hpp"
#include <array>

namespace ee::gameui::hud_pages {
using menu::controlId;

constexpr bool inventory(uint32_t page){
    return page==controlId("P_QuickInventory_pc") || page==controlId("P_QuickInventory_New");
}
constexpr bool saving(uint32_t page){
    return page==controlId("P_SavingScreen") || page==controlId("P_SavingScreen1");
}
constexpr bool training(uint32_t page){
    return page==controlId("P_MsgBox_Training") || page==controlId("P_MsgBox_Training2") ||
        page==controlId("P_Footer_training2");
}
constexpr bool handled(uint32_t page){
    return inventory(page) || saving(page) || training(page) ||
        page==controlId("P_endmission") || page==controlId("P_MenuGameOver") ||
        page==controlId("P_GameOverOnline") || page==controlId("P_MsgBox") ||
        page==controlId("P_VirtualKeyboard") || page==controlId("P_MusicsList");
}
inline constexpr std::array savingSteps{
    controlId("square2"),controlId("square1"),controlId("square"),controlId("square3"),controlId("square4")
};
inline constexpr float trainingBottom=650,modalActionStep=56,modalActionInset=12;

constexpr bool world(uint32_t page){
    return inventory(page) || saving(page) || training(page) || page==controlId("P_endmission");
}

inline menu::Layout dialogLayout(const menu::Page& controls,uint32_t page){
    menu::Layout layout(controls,false,page);
    if(page==controlId("P_GameOverOnline")){
        for(unsigned i=0;i<controls.count;++i){
            switch(controls.controls[i].id){
            case controlId("L_ChatBox"): layout.cells[i]={480,171,466,475}; break;
            case controlId("Slider_chat"): layout.cells[i]={480,661,466,44}; break;
            case controlId("L_Chat"): layout.cells[i]={480,720,336,55}; break;
            case controlId("B_Send"): layout.cells[i]={828,720,118,55}; break;
            case controlId("L_OverText"): layout.cells[i]={20,752,386,48}; break;
            }
        }
        return layout;
    }
    if(page!=controlId("P_MsgBox") && !training(page)) return layout;

    unsigned action=0,prompt=0;
    const unsigned actions=unsigned(std::count_if(controls.controls,controls.controls+controls.count,
        [](const auto& c){return c.id && c.kind==menu::Kind::Button;}));
    for(unsigned i=0;i<controls.count;++i){
        auto& control=controls.controls[i];
        if(training(page)){
            if(control.id && control.kind==menu::Kind::Button){
                if(page==controlId("P_Footer_training2"))
                    layout.cells[i]={362+140.f*action++,12,134,40};
                else layout.cells[i]={281,trainingBottom-(actions-action++)*modalActionStep-modalActionInset,438,49};
            }else layout.cells[i]={};
        }
        else if(control.id==controlId("L_MSG")) layout.cells[i]={287,305,426,346};
        else if(control.kind==menu::Kind::Button && control.id)
            layout.cells[i]={287+144.f*action++,731,134,54};
        else if(control.kind==menu::Kind::Text)
            layout.cells[i]={287,656+36.f*prompt++,426,33};
        else layout.cells[i]={};
    }
    return layout;
}

struct Slot { uint32_t id; menu::Cell box; };
inline constexpr std::array pcSlots{
    Slot{controlId("B_SlotItem01"),{402,423,62,28}},
    Slot{controlId("B_SlotItem02"),{337,423,62,28}},
    Slot{controlId("B_SlotItem03"),{272,423,62,28}},
    Slot{controlId("B_SlotItem04"),{207,423,62,28}},
    Slot{controlId("B_SlotItem05"),{142,423,62,28}},
    Slot{controlId("B_SlotItem06"),{77,423,62,28}},
    Slot{controlId("B_SlotItem07"),{12,423,62,28}},
    Slot{controlId("B_SlotAmmo01"),{402,393,62,28}},
    Slot{controlId("B_SlotAmmo02"),{337,393,62,28}},
    Slot{controlId("B_SlotAmmo03"),{272,393,62,28}},
    Slot{controlId("B_SlotAmmo04"),{207,393,62,28}},
    Slot{controlId("B_SlotAmmo05"),{142,393,62,28}}
};
inline constexpr std::array padSlots{
    Slot{controlId("B_SlotCenter"),{276,204,88,44}},
    Slot{controlId("B_SlotUp"),{276,155,88,44}},
    Slot{controlId("B_SlotDown"),{276,253,88,44}},
    Slot{controlId("B_SlotLeft"),{182,204,88,44}},
    Slot{controlId("B_SlotRight"),{370,204,88,44}}
};
}
