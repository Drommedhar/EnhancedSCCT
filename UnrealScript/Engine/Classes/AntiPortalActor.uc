//=============================================================================
// AntiPortalActor.
//=============================================================================

class AntiPortalActor extends Actor
	native
	placeable;

var() array<ZoneInfo>   ExtraZones;

defaultproperties
{
    bEdShouldSnap=True
    DrawType=DT_AntiPortal
}
