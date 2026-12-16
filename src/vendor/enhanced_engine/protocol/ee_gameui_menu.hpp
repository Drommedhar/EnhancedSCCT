#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace ee::gameui::menu {
constexpr int16_t hiddenCursor=-1;
constexpr int16_t encodeCursorX(int16_t x){return x==hiddenCursor?-2:x;}
enum class Kind : uint8_t { Text, Button, Item, Check, Slider, Edit };
enum class Role : uint8_t {
    Generic, Tab, Heading, Action, Primary, Secondary, Third, SaveName, SaveTime, NameHeader, TimeHeader,
    // No cell and no text: a settings tab opened over a paused mission, whose live world shows right of the shell.
    World
};
constexpr int visibleRows(Role role){
    if(role==Role::Generic) return 12;
    if(role==Role::SaveName) return 10;
    // The final keyboard action can have its bindings on the next native line.
    return role>=Role::Primary && role<=Role::Third?18:17;
}
struct Control {
    uint32_t id;
    Kind kind;
    uint8_t focused, enabled, checked;
    int32_t value;
    char text[243];
    Role role;
};
struct Page {
    uint32_t count;
    char name[60];
    Control controls[128];
};
static_assert(sizeof(Control)==256 && sizeof(Page)==32832);
constexpr uint32_t controlId(const char* name){
    uint32_t crc=~0u;
    for(;*name;++name){
        crc^=static_cast<uint8_t>(*name);
        for(int i=0;i<8;i++) crc=(crc>>1)^(0xedb88320u&(0u-(crc&1)));
    }
    return ~crc;
}
constexpr bool commandId(uint32_t id){
    switch(id){
    case controlId("B_Back"): case controlId("B_Exit"): case controlId("B_Save"):
    case controlId("B_Reset"): case controlId("B_Accept"): case controlId("B_Cancel"):
    case controlId("B_Next"): case controlId("B_Select"): case controlId("B_Create"):
    case controlId("B_Delete"): case controlId("B_Load"): case controlId("B_Continue"):
    case controlId("B_LoadMission"): case controlId("B_LoadSave"): return true;
    default: return false;
    }
}
constexpr bool mainPage(uint32_t page){
    return page==controlId("P_MenuGameType") || page==controlId("P_MenuSolo") || page==controlId("P_Pause");
}
inline bool valid(const Page& page){
    if(page.count>128 || page.name[59]) return false;
    for(unsigned i=0;i<page.count;i++){
        auto& control=page.controls[i];
        if(control.role>=Role::Heading && control.role<=Role::SaveTime && (control.value<0 || control.value>=4096)) return false;
        if(control.kind>Kind::Edit || control.text[242] || control.role>Role::World) return false;
        if(control.kind==Kind::Item && commandId(control.id)) return false;
    }
    return true;
}
struct Cell {
    float x,y,width,height;
};
// Every menu page is laid out in the Graphics settings page's space: thousandths of the window width and height,
// the shell panel on the left. The game keeps its cursor and clicks in its 640x480 menu space, centred at 4:3.
namespace shell {
inline constexpr float left=11,width=406,tabWidth=107,tabTop=68,tabHeight=51,listTop=209,row=49,tableRow=36,saveRow=40;
inline constexpr float actionTop=836,actionHeight=44,actionStep=50,promptTop=930,promptHeight=34,promptWidth=100;
inline constexpr float infoTop=686,infoBottom=910,cardLeft=470,cardWidth=490,cardTop=132,cardBodyTop=290;
}
struct Point {
    float x,y;
};
constexpr Point toShell(float nativeX,float nativeY,float width,float height){
    if(width<=0 || height<=0) return {-1,-1};
    float scale=height/480,left=(width-640*scale)/2;
    return {(left+nativeX*scale)*1000/width,nativeY*1000/480};
}
// The save's or mission's picture and the details panel under it share one column, centred right of the shell.
inline constexpr Cell previewArea{470,132,490,778};
// The details panel: padding, one row each for mission, difficulty and save time, and the gap above it.
inline constexpr float previewGap=20,previewPad=20,previewRow=50,previewRows=3;
inline constexpr float previewDetailsHeight=previewGap+2*previewPad+previewRows*previewRow;
inline constexpr Cell previewSource{62,72,153,152};
struct Rect {
    float left,top,right,bottom;
};
// The picture's place in window pixels: the source aspect, as large as the column allows with the details below it,
// the group centred in the area.
constexpr Rect previewTarget(float width,float height){
    float details=previewDetailsHeight*height/1000;
    float areaWidth=previewArea.width*width/1000,areaHeight=previewArea.height*height/1000-details;
    float aspect=previewSource.width/previewSource.height;
    float w=std::min(areaWidth,areaHeight*aspect),h=w/aspect;
    float left=(previewArea.x+previewArea.width/2)*width/1000-w/2;
    float top=(previewArea.y+previewArea.height/2)*height/1000-(h+details)/2;
    return {left,top,left+w,top+h};
}
// The save details the game shows beside its picture, read from its save info area.
constexpr int previewText(uint32_t id){
    switch(id){
    case controlId("L_Map"): return 0;
    case controlId("L_MapValue"): return 1;
    case controlId("L_Difficulty"): return 2;
    case controlId("L_DifficultyValue"): return 3;
    default: return -1;
    }
}
constexpr bool savePage(uint32_t page){
    return page==controlId("P_MenuSaveGame") || page==controlId("P_CoopSaveGame");
}
constexpr bool previewPage(uint32_t page){
    return page==controlId("P_MenuLoadGame") || page==controlId("P_MenuLoadLevel") ||
        page==controlId("P_CoopLoadGame") || savePage(page);
}
// A value cell's step under a point: 0 outside the value, -1 on its left half, +1 on its right half.
constexpr int sliderStep(const Cell& c,float x){
    float value=c.x+c.width*(239.f/406),middle=c.x+c.width*(316.f/406);
    if(x<value || x>=c.x+c.width) return 0;
    return x<middle?-1:1;
}
constexpr int tabColumn(uint32_t id){
    switch(id){
    case controlId("B_Controls"): return 1;
    case controlId("B_Sounds"): return 2;
    case controlId("B_Enhanced"): return 3;
    default: return 0;
    }
}
// The game's controller prompts ("A    LOAD"): no id, never enabled. They go to the hint line.
constexpr bool isPrompt(const Control& control){
    return control.kind==Kind::Button && !control.id && !control.enabled && control.role==Role::Generic;
}
constexpr bool isAction(const Control& control,bool listPage){
    return control.kind==Kind::Button && control.role!=Role::Tab && !isPrompt(control) &&
        (listPage || !control.id || commandId(control.id));
}
// On the fixed main pages, a button that repeats a list row (the main menu's Exit) gets no cell: the row stands for it.
// Pages with user entries keep both: a profile may be named like a command.
inline int twin(const Page& page,const Control& control,bool main){
    if(!main || control.kind!=Kind::Button || control.role==Role::Tab || isPrompt(control)) return -1;
    auto same=[](const char* a,const char* b){
        for(;*a && *b;++a,++b)
            if((*a>='A' && *a<='Z'?*a|32:*a)!=(*b>='A' && *b<='Z'?*b|32:*b)) return false;
        return *a==*b;
    };
    for(unsigned i=0;i<page.count && i<128;i++){
        auto& row=page.controls[i];
        if(row.kind==Kind::Item && *row.text && same(row.text,control.text)) return int(i);
    }
    return -1;
}
// Text the presenter shows in the focus card instead of a row: a paragraph (the briefing, the training videos'
// introduction), or a line that repeats a list row (the loadout page's current pick).
inline bool cardText(const Page& page,const Control& control){
    if(control.kind!=Kind::Text || control.role!=Role::Generic) return false;
    if(std::strlen(control.text)>65) return true;
    for(unsigned i=0;i<page.count && i<128;i++){
        auto& row=page.controls[i];
        if(row.kind==Kind::Item && std::strcmp(row.text,control.text)==0) return true;
    }
    return false;
}
// The settings tabs' bindings sit under the numbered heading like Graphics' rows; their other rows and the
// page's commands follow the Graphics grid: value rows under the table, commands in one row above the hints.
namespace settings {
inline constexpr float headerTop=196,headerBottom=232,tableTop=240,rowsTop=612;
// The hint bar of every settings tab, Graphics included: two lines of fixed key-cap slots. The upper line moves
// (Tab, PgUp / PgDn, arrows, Enter), the lower one holds the page's commands in one order, each cap clickable.
inline constexpr float hintLeft=20,hintStep=102,hintWidth=98,hintHeight=34,moveTop=880,commandTop=930;
inline constexpr unsigned hintColumns=4;
constexpr Cell hint(unsigned column,bool command){
    return {hintLeft+hintStep*column,command?commandTop:moveTop,hintWidth,hintHeight};
}
// Save, Default, Back, Exit: the commands' column on the lower line, -1 for any other control.
constexpr int command(uint32_t id){
    switch(id){
    case controlId("B_Save"): return 0;
    case controlId("B_Reset"): return 1;
    case controlId("B_Back"): return 2;
    case controlId("B_Exit"): return 3;
    default: return -1;
    }
}
// The column under a point on the lower line, or -1.
constexpr int commandAt(float x,float y){
    if(y<commandTop || y>=commandTop+hintHeight || x<hintLeft) return -1;
    auto column=unsigned((x-hintLeft)/hintStep);
    return column<hintColumns && x-hintLeft-hintStep*column<hintWidth?int(column):-1;
}
}
// Every other menu page shows its commands the same way: key caps on the hint bar, never a button row. One order
// for every page (the settings tabs' Save, Default, Back, Exit keep theirs within it), one key per command, each cap
// clickable; a page shows the commands it has. Four caps a line, the lines stacked up from the bottom one, and the
// moves line (arrows, Enter) above them.
namespace commands {
struct Command {
    uint32_t id;
    const char* label;
    const char* key;
    uint8_t vk;
};
inline constexpr uint8_t escape=0x1B;
inline constexpr Command table[]={
    {controlId("B_Select"),"Select","F5",0x74},{controlId("B_Load"),"Load","F5",0x74},
    {controlId("B_Play"),"Play","F5",0x74},{controlId("B_Join"),"Join","F5",0x74},
    {controlId("B_Continue"),"Continue","F5",0x74},{controlId("B_Accept"),"Accept","F5",0x74},
    {controlId("B_Next"),"Next","F5",0x74},
    {controlId("B_LoadMission"),"Missions","F6",0x75},{controlId("B_LoadSave"),"Saves","F6",0x75},
    {controlId("B_Rename"),"Rename","F6",0x75},{controlId("B_Refresh"),"Refresh","F6",0x75},
    {controlId("B_Filter"),"Filter","F7",0x76},{controlId("B_LoadGame"),"Load game","F7",0x76},
    {controlId("B_Create"),"Create","F2",0x71},{controlId("B_Save"),"Save","F2",0x71},
    {controlId("B_Delete"),"Delete","Del",0x2E},{controlId("B_Reset"),"Default","F3",0x72},
    {controlId("B_Cancel"),"Cancel","Esc",escape},{controlId("B_Back"),"Back","Esc",escape},
    {controlId("B_BackToMain"),"Back","Esc",escape},{controlId("B_ClosePage"),"Close","Esc",escape},
    {controlId("B_Close"),"Close","Esc",escape},
    {controlId("B_Exit"),"Exit","F4",0x73},{controlId("B_BackToGame"),"Exit","F4",0x73},
};
inline constexpr int tableSize=int(sizeof table/sizeof table[0]);
// A page's own buttons outside the table (a lobby's Refresh-like actions) follow the F7 group, keyed F8 to F11
// in the page's order; their caps carry the game's text.
inline constexpr Command extras[]={{0,nullptr,"F8",0x77},{0,nullptr,"F9",0x78},{0,nullptr,"F10",0x79},{0,nullptr,"F11",0x7A}};
inline constexpr int extraRank=2*13-1;
constexpr int find(uint32_t id){
    for(int i=0;i<tableSize;i++)
        if(table[i].id==id) return i;
    return -1;
}
// Pages whose buttons are their content, not commands: a message box's answers, the training prompts, the
// on-screen keyboard, the briefing and loadout, the quick inventory and the keypad.
constexpr bool own(uint32_t page){
    switch(page){
    case controlId("P_MsgBox"): case controlId("P_MsgBox_Training"): case controlId("P_MsgBox_Training2"):
    case controlId("P_Footer_training2"): case controlId("P_VirtualKeyboard"): case controlId("P_Briefing"):
    case controlId("P_LoadOut"): case controlId("P_LoadOut2"): case controlId("P_QuickInventory_pc"):
    case controlId("P_QuickInventory_New"): case controlId("P_KeyPad"): case controlId("EHackingGameplay"):
    case controlId("P_endmission"): return true;
    default: return false;
    }
}
inline constexpr float lineStep=settings::commandTop-settings::moveTop;
struct Bar {
    static constexpr unsigned capacity=32;
    unsigned count=0,extraCount=0;
    int16_t index[capacity]{};
    int16_t rank[capacity]{};
    Command command[capacity]{};
    // `all`: every button of the page is a command (list pages); otherwise only the table's.
    void build(const Page& page,uint32_t id,bool all,bool main){
        if(own(id)) return;
        for(unsigned i=0;i<page.count && i<128;i++){
            auto& c=page.controls[i];
            if(c.kind!=Kind::Button || c.role!=Role::Generic || isPrompt(c) || twin(page,c,main)>=0) continue;
            if(int r=find(c.id);r>=0) add(int(i),2*r,table[r]);
            else if(all && *c.text && extraCount<4) add(int(i),extraRank,extras[extraCount++]);
        }
        // The fixed order; the page's own order within a rank.
        for(unsigned a=1;a<count;a++)
            for(unsigned b=a;b>0 && rank[b]<rank[b-1];b--){
                std::swap(index[b],index[b-1]);
                std::swap(rank[b],rank[b-1]);
                std::swap(command[b],command[b-1]);
            }
    }
    void add(int i,int r,const Command& c){
        if(count>=capacity) return;
        index[count]=int16_t(i);
        rank[count]=int16_t(r);
        command[count++]=c;
    }
    unsigned lines() const {return (count+settings::hintColumns-1)/settings::hintColumns;}
    // The moves line: right above the commands, or alone on the bottom line of a page without any.
    float movesTop() const {return count?settings::commandTop-lineStep*float(lines()):shell::promptTop;}
    Cell cell(unsigned k) const {
        float top=settings::commandTop-lineStep*float(lines()-1)+lineStep*float(k/settings::hintColumns);
        return {settings::hintLeft+settings::hintStep*float(k%settings::hintColumns),top,settings::hintWidth,settings::hintHeight};
    }
    int at(int control) const {
        for(unsigned k=0;k<count;k++)
            if(index[k]==control) return int(k);
        return -1;
    }
    // The cap a key presses, or -1.
    int key(uint8_t vk) const {
        for(unsigned k=0;k<count;k++)
            if(command[k].vk==vk) return int(k);
        return -1;
    }
    bool hasEscape() const {return key(escape)>=0;}
};
}
struct Layout {
    unsigned last=0;
    bool bindings=false, saves=false, tabs=false, listPage=false;
    Cell cells[128]{};
    commands::Bar bar;
    explicit Layout(const Page& page,bool joystick=false,uint32_t id=0){
        saves=savePage(id);
        int base=4096;
        for(unsigned i=0;i<page.count;i++){
            auto& c=page.controls[i];
            bindings|=c.role>=Role::Heading && c.role<=Role::Third;
            saves|=c.role>=Role::SaveName && c.role<=Role::TimeHeader;
            tabs|=c.role==Role::Tab;
            if(c.role>=Role::Heading && c.role<=Role::SaveTime && c.value<base) base=c.value;
        }
        last=std::min(page.count,128u);
        auto end=page.controls+last;
        listPage=std::any_of(page.controls,end,[](auto& c){return c.kind==Kind::Item;}) &&
            std::none_of(page.controls,end,[](auto& c){return c.kind==Kind::Slider || c.kind==Kind::Check;});
        // The settings tabs keep their own four commands; every other page puts its commands on the bar.
        if(!tabs) bar.build(page,id,listPage,mainPage(id));
        for(unsigned k=0;k<bar.count;k++) cells[bar.index[k]]=bar.cell(k);
        unsigned prompts=0;
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            // The save details have no cell: the presenter draws them in the panel under the picture.
            if(previewPage(id) && previewText(c.id)>=0) continue;
            // A settings tab draws its own hint bar; the game's controller prompts there keep no cell.
            if(isPrompt(c)){
                if(!tabs) cells[i]={20+shell::promptWidth*prompts++,bar.movesTop(),shell::promptWidth-4,shell::promptHeight};
            }
            else if(c.role==Role::Tab)
                cells[i]={shell::tabWidth*tabColumn(c.id),shell::tabTop,shell::tabWidth,shell::tabHeight};
            else if(settingsCommand(c))
                cells[i]=settings::hint(unsigned(settings::command(c.id)),true);
        }
        if(bindings || saves) table(page,base,joystick,id);
        else regular(page,mainPage(id),previewPage(id));
    }
    // On a settings tab the commands are key caps on the hint bar, not a button row.
    bool settingsCommand(const Control& c) const {
        return tabs && c.kind==Kind::Button && c.role==Role::Generic && settings::command(c.id)>=0;
    }
    bool placed(unsigned i,const Control& c,bool preview) const {
        return isPrompt(c) || c.role==Role::Tab || c.role==Role::World || settingsCommand(c) || bar.at(int(i))>=0 ||
            (preview && previewText(c.id)>=0);
    }
    // The last line of a page's remaining buttons (none of them commands): above the bar's moves line.
    float actionBottom() const {
        return bar.count?bar.movesTop()-shell::actionStep:shell::actionTop;
    }
    void regular(const Page& page,bool main,bool preview){
        unsigned rows=0, actions=0, edits=0, focus=0, info=0;
        for(unsigned i=0;i<last;i++){
            auto& control=page.controls[i];
            if(placed(i,control,preview) || (main && control.kind==Kind::Text) || twin(page,control,main)>=0 ||
                (!main && cardText(page,control))) continue;
            if(isAction(control,listPage)) ++actions;
            else if(listPage && control.kind==Kind::Edit) ++edits;
            else{
                if(control.focused) focus=rows;
                ++rows;
            }
        }
        unsigned actionLines=(actions+3)/4;
        // Without a button row the list reaches down to the bar's moves line.
        float actionsTop=actionLines || !bar.count?actionBottom()-shell::actionStep*(actionLines?actionLines-1:0):bar.movesTop();
        float editTop=actionsTop-(shell::row+6)*edits;
        float bottom=editTop-8;
        unsigned perColumn=std::max(1,int((bottom-shell::listTop)/shell::row));
        if(main) perColumn=std::min(perColumn,9u);
        unsigned columns=main || preview || rows<=perColumn?1:2;
        unsigned capacity=perColumn*columns, start=focus/capacity*capacity;
        float width=shell::width/columns, buttonWidth=shell::width/4;
        unsigned row=0, action=0, edit=0;
        for(unsigned i=0;i<last;i++){
            auto& control=page.controls[i];
            if(placed(i,control,preview) || twin(page,control,main)>=0 || (!main && cardText(page,control))) continue;
            if(main && control.kind==Kind::Text){
                cells[i]={shell::cardLeft+24,shell::cardBodyTop+40.f*info++,shell::cardWidth-48,36};
                continue;
            }
            if(isAction(control,listPage)){
                cells[i]={shell::left+buttonWidth*(action%4),actionsTop+shell::actionStep*(action/4),buttonWidth-6,shell::actionHeight};
                ++action;
                continue;
            }
            if(listPage && control.kind==Kind::Edit){
                cells[i]={shell::left,editTop+(shell::row+6)*edit++,shell::width,shell::row};
                continue;
            }
            if(row>=start && row<start+capacity){
                unsigned index=row-start;
                cells[i]={shell::left+width*(index/perColumn),shell::listTop+shell::row*(index%perColumn),width-4,shell::row};
            }
            ++row;
        }
    }
    // The keyboard page interleaves action labels and their key slots on adjacent native lines.
    // Keep the original value for clicks, and anchor a slot to its label even with empty columns.
    int bindingRow(const Page& page,const Control& item) const {
        int position=-1;
        bool matched=false;
        for(unsigned i=0;i<page.count;i++){
            auto& label=page.controls[i];
            if(label.role!=Role::Heading && label.role!=Role::Action) continue;
            if(label.value<=item.value) ++position;
            if(label.value==item.value || (label.role==Role::Action && item.value==label.value+1)) matched=true;
        }
        return matched?position:-1;
    }
    void table(const Page& page,int base,bool joystick,uint32_t id){
        bool preview=previewPage(id), saveEditor=savePage(id);
        unsigned footer=0, footers=0;
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            if(!placed(i,c,preview) && !(saveEditor && c.kind==Kind::Edit) && c.role==Role::Generic) ++footers;
        }
        if(bindings && tabs) return settingsTable(page,joystick);
        unsigned footerColumns=bindings?2:4, footerLines=(footers+footerColumns-1)/footerColumns;
        float footerTop=bindings?600:actionBottom()-shell::actionStep*(footerLines?footerLines-1:0);
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            if(placed(i,c,preview)) continue;
            if(saveEditor && c.kind==Kind::Edit){
                cells[i]={shell::left,676,shell::width,shell::row};
                continue;
            }
            float y=shell::listTop+28+(float(c.value)-base)*shell::saveRow;
            if(c.role>=Role::SaveName && c.role<=Role::SaveTime && c.value-base>=visibleRows(Role::SaveName)) continue;
            if(c.role>=Role::Heading && c.role<=Role::Third){
                int row=bindingRow(page,c);
                if(row<0 || row>=10) continue;
                y=shell::listTop+row*shell::tableRow;
            }
            float h=c.role>=Role::Heading && c.role<=Role::Third?shell::tableRow:shell::saveRow;
            switch(c.role){
            case Role::Heading: cells[i]={shell::left,y,shell::width,h}; break;
            case Role::Action: cells[i]={shell::left,y,joystick?289.f:172.f,h}; break;
            case Role::Primary: cells[i]=joystick?Cell{302,y,115,h}:Cell{185,y,76,h}; break;
            case Role::Secondary: cells[i]={263,y,76,h}; break;
            case Role::Third: cells[i]={341,y,76,h}; break;
            case Role::NameHeader: cells[i]={shell::left,shell::listTop-12,250,36}; break;
            case Role::TimeHeader: cells[i]={263,shell::listTop-12,154,36}; break;
            case Role::SaveName: cells[i]={shell::left,y,250,h}; break;
            case Role::SaveTime: cells[i]={263,y,154,h}; break;
            default:{
                float w=shell::width/footerColumns;
                cells[i]={shell::left+w*(footer%footerColumns),footerTop+shell::actionStep*(footer/footerColumns),w-6,shell::actionHeight};
                ++footer;
            }
            }
        }
    }
    // Controls and Joystick tabs: the binding table under the heading, the page's settings (sensitivity, invert,
    // the joystick page) as full-width rows under it, above the hint bar that holds the commands.
    void settingsTable(const Page& page,bool joystick){
        unsigned row=0;
        constexpr float rowsBottom=settings::moveTop-8;
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            if(placed(i,c,false)) continue;
            if(c.role>=Role::Heading && c.role<=Role::Third){
                int line=bindingRow(page,c);
                if(line<0 || line>=10) continue;
                float y=settings::tableTop+line*shell::tableRow,h=shell::tableRow;
                switch(c.role){
                case Role::Heading: cells[i]={shell::left,y,shell::width,h}; break;
                case Role::Action: cells[i]={shell::left,y,joystick?289.f:172.f,h}; break;
                case Role::Primary: cells[i]=joystick?Cell{302,y,115,h}:Cell{185,y,76,h}; break;
                case Role::Secondary: cells[i]={263,y,76,h}; break;
                default: cells[i]={341,y,76,h}; break;
                }
                continue;
            }
            if(c.role!=Role::Generic || c.kind==Kind::Text) continue;
            if(settings::rowsTop+shell::row*(row+1)<=rowsBottom)
                cells[i]={shell::left,settings::rowsTop+shell::row*row++,shell::width-4,shell::row};
        }
    }
    int hit(float x,float y) const {
        for(unsigned i=0;i<last;i++){
            auto& box=cells[i];
            if(x>=box.x && x<box.x+box.width && y>=box.y && y<box.y+box.height) return int(i);
        }
        return -1;
    }
};
}
