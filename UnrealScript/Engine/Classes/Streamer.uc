class Streamer extends Object
	editinlinenew
	hideCategories(Object)
	noexport
	DontSortProp
	native;
   
var         native transient int 	m_textureStreamer;
var(Texture) bool        		    bUseTextureStreaming;      // texture streaming based on BSP zones
var(Texture) int         		    texturePoolSizeK;          // mem pool size reserved for texture streaming
var(Texture) array<string>         	sharedTextureFile;         // shared texture bigfiles
var         native transient int 	m_staticMeshStreamer;
var(StaticMesh) bool                bUseStaticMeshStreaming;   // static mesh streaming
var(StaticMesh) int                 staticMeshPoolSizeK;       // mem pool size reserved for staticmesh streaming
var(StaticMesh) array<string>       sharedStaticMeshFile;      // shared staticmesh bigfiles
var transient const Level			m_level;				   // Level object.
var transient float                 m_lastIdleTime;            // last time all streamers were idle (not loading)

defaultproperties
{
    texturePoolSizeK=5120
    staticMeshPoolSizeK=1024
}