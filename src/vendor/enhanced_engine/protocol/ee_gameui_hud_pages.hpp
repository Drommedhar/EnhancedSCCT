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

// The message box (quit, overwrite and the like) is as tall as its content: the title, the message's lines at about
// 52 characters each, its prompt lines and one row of centred buttons. The presenter and the game's clicks use it.
struct MessageBox {
    menu::Cell frame,body;
    float promptTop,buttonTop,buttonLeft;
};
inline constexpr float messageWidth=460,messageButton=134,messageGap=10,messageLine=36,messageButtonHeight=54;
inline MessageBox messageBox(const menu::Page& controls){
    unsigned length=0,prompts=0,buttons=0;
    for(unsigned i=0;i<controls.count && i<128;++i){
        auto& c=controls.controls[i];
        if(c.id==controlId("L_MSG")) length=std::max<unsigned>(length,unsigned(std::strlen(c.text)));
        else if(c.kind==menu::Kind::Button && c.id) ++buttons;
        else if(c.kind==menu::Kind::Text) ++prompts;
    }
    float lines=float(std::clamp((length+51)/52,1u,10u));
    float body=lines*messageLine+8,height=90+body+prompts*messageLine+(buttons?24+messageButtonHeight:0)+24;
    float top=500-height/2,left=500-messageWidth/2;
    float row=buttons*messageButton+(buttons?buttons-1:0)*messageGap;
    return {{left,top,messageWidth,height},{left+17,top+90,messageWidth-34,body},top+90+body,
        top+height-24-messageButtonHeight,500-row/2};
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
    const auto box=messageBox(controls);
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
        else if(control.id==controlId("L_MSG")) layout.cells[i]=box.body;
        else if(control.kind==menu::Kind::Button && control.id)
            layout.cells[i]={box.buttonLeft+(messageButton+messageGap)*action++,box.buttonTop,messageButton,messageButtonHeight};
        else if(control.kind==menu::Kind::Text)
            layout.cells[i]={box.body.x,box.promptTop+messageLine*prompt++,box.body.width,messageLine-3};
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
