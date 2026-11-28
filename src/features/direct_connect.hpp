#pragma once

// Replaces the private address with the DirectConnect host address if host is that address
// otherwise host is unchanged.
std::string DirectConnect_Redirect(const std::string& host);

// Looks host up and makes it the DirectConnect host from the next LAN query on, saving it to the ini unless !save.
// False if the hooks are not installed or the name does not resolve.
bool DirectConnect_SetTarget(const std::string& host, bool save = true);

// The DirectConnect host as last saved, empty if none.
std::string DirectConnect_Host();

// True if a LAN game announcing this address (a LAN list row's) is the DirectConnect host.
bool DirectConnect_IsTarget(const wchar_t* address);
