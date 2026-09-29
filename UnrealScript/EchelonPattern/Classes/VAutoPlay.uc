//=============================================================================
// VAutoPlay
//=============================================================================
class VAutoPlay extends V07_UNhq;

var int DoorsOpenTrigger;
var int missionCompleted;
var int NokillStart;
var int TimeOver;

function PostBeginPlay()
{
	DoorsOpenTrigger = 0;
	missionCompleted = 0;
	NokillStart = 0;
	TimeOver = 0;
}
