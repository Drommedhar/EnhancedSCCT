//=============================================================================
// Class.........: UbiAccountManager
// Description...: Manage user's GameService accounts in a config file
//=============================================================================

class UbiAccountManager extends Object
	config(UbiAccounts)
	native;

struct native Account
{
	var 	string 			UserName;
	var		array<byte> 	Pass;
	var 	bool			bSavePass;
};

var 	config bool 	bAutoLogin;
var 	config int		iAutoLoginIndex;
var 	config bool		bShowTermsOfUse;

var config array<Account> Accounts;

cpptext
{
	void AddUbiAccount(TCHAR * szUbiAcntName, TCHAR * szUbiPassword, UBOOL bSaveUbiPassword, UBOOL _bAutoLogin);
	bool GetUbiAccountIndex(TCHAR * szUbiAcntName, TCHAR * szUbiPassword, INT &iIndex);
	bool GetUbiAccountFromIndex(INT iIndex, TCHAR *szUbiAcntName, TCHAR *szUbiPassword);
	bool SetPasswordForIndex(INT iIndex,TCHAR *szUbiPassword);
	FString GetUserName(INT index);
	FString GetPass(INT index);
	int GetIndex(TCHAR * SAccountName);
	int GetNum();
	bool GetSavePass(INT i);
	FString GetAutoLogUserName();
	int GetAutoLogIndex();
	void RemoveIndex(INT i);
	void Crypt(TArray<BYTE> *inp,TArray<BYTE> *key);
	TArray<BYTE> Gloubiboulgatizator(TCHAR *In, TCHAR *Key,TArray<BYTE> *OutArray);
	FString DeGloubiboulgatizator(TArray<BYTE> *In, TCHAR *Key);
	void SetShowTermsOfUse(UBOOL _bShowTermsOfUse);
	bool GetShowTermsOfUse();
}

defaultproperties
{
    iAutoLoginIndex=-1
    bShowTermsOfUse=True
}