//=============================================================================
// P_11_KokuboSosho_Missile
//=============================================================================
class P_11_KokuboSosho_Missile extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Mus_Common.uax

// EVENTS //////////////////////////////////////////////////////////////////////

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
    if (!bDisableMessages)
    {
        switch (Event.EventType)
        {
        default:
            break;
        }
    }
}

// GetVariableValueStrings
function String GetVariableValueStrings()
{
    local String strOutput;


    return strOutput;
}

function InitPattern()
{
    local Pawn P;
    local Actor A;

    Super.InitPattern();

    ForEach DynamicActors(class'Pawn', P)
    {
    }

    ForEach AllActors(class'Actor', A)
    {
        if (A.name == 'SM_ISDF_Walls1_KKS_4')
            SoundActors[0] = A;
    }

    if (!bInit)
    {
		bInit = true;
    }

}


// PATTERN /////////////////////////////////////////////////////////////////////

auto state Pattern
{

PEDBegin:
    Log("This pattern handles the servers' launching of a missile, its countdown etc.");
TimerMissile:
    Log("Start of the timer for the launch.");
    Sleep(2);
    DisplaySleep(180);
    Sleep(180);
    SendPatternEvent('Comm', 'ServersFailedCommunications');
    End();
CancelMissile:
    Log("Servers blowing up, canceling the timer.");
    StopDisplayingSleep();
    TriggerDynamicEvent('ISDFblows');
    SendPatternEvent('War', 'TheEnd');
    End();
TimerLastC4:
    Log("Start of the onscreen timer for the last C4");
    Sleep(4);
    SendPatternEvent('SamGen', 'SamGenericsFrustrated');
	SoundActors[0].PlaySound(Sound'SCX_Mus_Common.Play_theme_Mus_Gen_SpyRoom_3', SLOT_SFX);
    DisplaySleep(11);
    Sleep(11);
    End();
PEDEnd:
    End();
}

