//=============================================================================
// P_Test1_conversation
//=============================================================================
class P_Test1_conversation extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Voice_10Bathhouse.uax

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

function string GetVariableValueStrings()
{
	local string strOutput;

	return strOutput;
}

function InitPattern()
{
	local Pawn P;

	super.InitPattern();
	foreach DynamicActors(Class'Engine.Pawn', P)
	{
		if (P.Name == 'EJapaneseSDFSoldier2')
		{
			Members[1] = P.Controller;
		}
		if (P.Name == 'EJapaneseSDFSoldier1')
		{
			Members[2] = P.Controller;
		}
	}
	if (!bInit)
	{
		bInit = true;
	}
}

auto state Pattern
{
PEDBegin:
Start_Conv:
	Log("Trigger a conversation");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(1670.3356934, 242.2282867, 10.0000000), , 'GuyA', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(2, GOAL_MoveTo, '666', 9, vect(1801.0000000, 241.0000000, 10.0000000), , 'GuyB', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(1670.3356934, 242.2282867, 10.0000000), , 'GuyA', , , , , MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(2, GOAL_Wait, '666', 8, vect(1801.0000000, 241.0000000, 10.0000000), , 'GuyB', , , , , MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	WaitForGoal(GOAL_MoveTo, 1, , 'None');
	WaitForGoal(GOAL_MoveTo, 2, , 'None');
	BeginConversation(TR_CONVERSATION, 1, , , , , , , , , 1, 2, , , , true, false);
	Talk(Sound'SCX_Voice_10Bathhouse.Play_BRF_10_000_01Lam', 1, , , 0.0000000, false);
	Talk(Sound'SCX_Voice_10Bathhouse.Play_BRF_10_000_02Gri', 2, , , 0.0000000, false);
	EndConversation(false);
	ResetGoals(1, 'None');
	ResetGoals(2, 'None');
	Goal_Set(1, GOAL_Patrol, '666', 9, , , , 'PATROLGUY');
	Goal_Set(2, GOAL_Wait, '666', 9, vect(1605.0000000, -586.0000000, 22.0000000), , 'blabla', , , , , MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	End();
PEDEnd:
	End();
}
