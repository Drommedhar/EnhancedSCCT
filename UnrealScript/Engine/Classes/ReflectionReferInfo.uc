class ReflectionReferInfo extends Info
	native
	placeable;

#exec Texture Import File=Textures\reflection.pcx Name=S_ReflectionInfo Mips=Off MASKED=1 NOCONSOLE

var bool	bReflectionCachingValid;

defaultproperties
{
    Texture=Texture'Engine.S_ReflectionInfo'
}