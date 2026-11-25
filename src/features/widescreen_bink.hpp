#pragma once

// WidescreenBink as stored in EnhancedSCCT.ini.
bool WidescreenBink_Enabled();

// Turns the _Widescreen movies on or off from the next movie opened, and writes it to EnhancedSCCT.ini.
void WidescreenBink_Set(bool enabled);

// Reopens the menu movie on the page, so a changed setting shows at once. Movies without a _Widescreen
// version are left playing.
void WidescreenBink_Reopen(void* menus, void* page);
