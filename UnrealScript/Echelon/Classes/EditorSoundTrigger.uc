class EditorSoundTrigger extends ESoundTrigger
	placeable;

event SetDefaults()
{
	PlaySound( SoundEvent, SLOT_SFX );
}

event Destroyed()
{
	StopAllSounds();
}

defaultproperties
{
    SoundEvent=Sound'SCX_Electronic.Play_Sfx_Mic_Scan_1'
}