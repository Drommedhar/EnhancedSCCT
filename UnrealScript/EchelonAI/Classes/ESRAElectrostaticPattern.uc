///////////////////////////////////////////////////////////////////////////////////////
//ESRAElectrostaticPattern.uc
class ESRAElectrostaticPattern extends EPattern;

var ESRAElectrostatic SRARef;
var bool    bDidEntry;

auto state Pattern
{

SRABegin:

    bDidEntry = false;
    if(SRARef == None)
    {
        SRARef = ESRAElectrostatic(Owner);
    }

    AI = EAIController(Members[1]);
    SetOwner(AI);

    if((AI != None) && (AI.Pattern != None))
    {
        sleep(0.5f);
        AI.Pattern.SendBarkRequest(AI_CHANGED_MALFUNCTIONING);
    }

    // Move to electrostatic object
    GOAL_MoveTo('ESRAElectrostatic_MoveTo', 1, SRARef.GetActionLocation(AI), MOVE_NotSpecified, SRARef.GetFocus().Location + vect(0.0f, 0.0f, 50.0f));
    WaitForGoal(GOAL_MoveTo, 1, 'SRAEnd','ESRAElectrostatic_MoveTo');

    // Wait a little in front of tv, focusing on it
    GOAL_Wait('ESRAElectrostatic_WaitA', 1, MOVE_NotSpecified, SRARef.GetFocus().Location + vect(0.0f, 0.0f, 50.0f), 0.5f);
    WaitForGoal(GOAL_Wait, 1, 'SRAEnd','ESRAElectrostatic_WaitA');

    // Play entry animation
    GOAL_Anim('ESRAElectrostatic_Entry',, 1, SRARef.Entry_AnimName, MOVE_NotSpecified);
    WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'ESRAElectrostatic_Entry');

    // Play A Anim
    
    GOAL_Anim('ESRAElectrostatic_AnimA',, 1, SRARef.Anim_AnimName, MOVE_NotSpecified);
    WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'ESRAElectrostatic_AnimA');
    bDidEntry = true;

    while (SRARef.ElectroGO.IsInState('s_Malfunctioning'))
    {
        // Play B Anim
        GOAL_Anim('ESRAElectrostatic_AnimB',, 1, SRARef.AnimB_AnimName, MOVE_NotSpecified);
        WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'ESRAElectrostatic_AnimB');

        // Play A Anim
        GOAL_Anim('ESRAElectrostatic_AnimA2',, 1, SRARef.Anim_AnimName, MOVE_NotSpecified);
        WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'ESRAElectrostatic_AnimA2');
    }

    if(bDidEntry)
    {
        // Play exit animation
        GOAL_Anim('ESRAElectrostatic_Exit',, 1, SRARef.Exit_AnimName, MOVE_NotSpecified, , , , , , , , , , true);
        WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'ESRAElectrostatic_Exit'); 
    }

    // Again, wait a little in front of tv, focusing on it
    GOAL_Wait('ESRAElectrostatic_WaitB', 1, MOVE_NotSpecified, SRARef.GetFocus().Location + vect(0.0, 0.0, 50.0f), 0.5f);
    WaitForGoal(GOAL_Wait, 1, 'SRAEnd','ESRAElectrostatic_WaitB');



SRAEnd:
    SRARef.ReleaseOwnerLock();
    SRARef.AttachOff();
    End();
}
