//=============================================================================
// V07_UNhq
//=============================================================================
class V07_UNhq extends EVariable;

var int DoorsOpenTrigger;
var int missionCompleted;
var int NokillStart;
var int TimeOver;

function string GetLevelVariableValueStrings()
{
	local string strOutput;

	strOutput = strOutput @ "DoorsOpenTrigger =" @ string(DoorsOpenTrigger) $ "LINE_BREAK";
	strOutput = strOutput @ "missionCompleted =" @ string(missionCompleted) $ "LINE_BREAK";
	strOutput = strOutput @ "NokillStart =" @ string(NokillStart) $ "LINE_BREAK";
	strOutput = strOutput @ "TimeOver =" @ string(TimeOver) $ "LINE_BREAK";
	return strOutput;
}

function PostBeginPlay()
{
	DoorsOpenTrigger = 0;
	missionCompleted = 0;
	NokillStart = 0;
	TimeOver = 0;
}
