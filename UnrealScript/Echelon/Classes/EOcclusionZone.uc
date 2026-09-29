class EOcclusionZone extends Actor
	native
	placeable
	SoundActor;

#exec Texture Import File=..\Engine\Textures\S_OccZone.pcx Name=OccZone Mips=Off MASKED=1 NOCONSOLE

var (Sound) array<EZoneInfo> IncludedZones;

defaultproperties
{
    bHidden=true
    Texture=Texture'Echelon.OccZone'
}