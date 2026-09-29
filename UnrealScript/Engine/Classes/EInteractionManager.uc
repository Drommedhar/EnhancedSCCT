class EInteractionManager extends Object
	native;

var array<EInteractObject>	Interactions;
var int						SelectedInteractions;

var const GlobalInteractionManager GIM;

var PlayerController m_PC;

native(1840) final function bool IsPresent( class<EInteractObject> InteractionClass, out EInteractObject InteractObj );
native(1841) final function bool SelectNextItem();
native(1842) final function bool SelectPreviousItem();
native(1843) final function ShowExit( EInteractObject ExitInt );
native(1844) final function AddInteractionObj( EInteractObject Object );
native(1845) final function RemoveInteractionObj( EInteractObject Object );
native(1846) final function int GetNbInteractions();
native(1847) final function EInteractObject CPPGetCurrentInteraction();
native(1848) final function InitInteract(EInteractObject Object);
native(1849) final function Interact(EInteractObject Object);
native(1850) final function PostInteract(EInteractObject Object);

cpptext
{
	UEInteractionManager();
	void linkToGIM(APlayerController*, UGlobalInteractionManager *);
	void addInteractObj(AEInteractObject *);
	void removeInteractionObj(AEInteractObject *);

	bool NextInteract();
	bool PreviousInteract();

	int GetNbInteractions();

	AEInteractObject* GetCurrentInteraction();
	AEInteractObject* GetInteraction(int iInteraction);
}
