///////////////////////////////////////////////////////////////////////////////////////
//ESRAPickablePattern.uc
class ESRAPickablePattern extends EPattern;

var ESRA SRARef;

auto state Pattern
{

SRABegin:
    if(SRARef == None)
    {
        SRARef = ESRA(Owner);
    }

    AI = EAIController(Members[1]);
    SetOwner(AI);

    // Move to pickable object
    GOAL_MoveTo('SRAPlayAnim_MoveTo', 1, SRARef.GetActionLocation(AI), MOVE_NotSpecified, SRARef.GetFocus().Location);
    WaitForGoal(GOAL_MoveTo, 1, 'SRAEnd','SRAPlayAnim_MoveTo');

    // Play pickup animation
    GOAL_Anim('SRAPlayAnim_AnimA',, 2, SRARef.Anim_AnimName, MOVE_NotSpecified);
    WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'SRAPlayAnim_AnimA');

    // Move to drop location
    GOAL_MoveTo('SRAPlayAnim_MoveToB', 1, SRARef.GetActionLocation(AI, true), MOVE_NotSpecified, SRARef.GetFocus(true).Location, , , , , 'PickStNmWk2', 115.414f);
    WaitForGoal(GOAL_MoveTo, 1, 'SRAEnd','SRAPlayAnim_MoveToB');

    // Play drop animation
    GOAL_Anim('SRAPlayAnim_AnimB',, 2, SRARef.AnimB_AnimName, MOVE_NotSpecified);
    WaitForGoal(GOAL_Anim, 1, 'SRAEnd', 'SRAPlayAnim_AnimB'); 

SRAEnd:
    SRARef.ReleaseOwnerLock();
    SRARef.AttachOff();
    End();
}
