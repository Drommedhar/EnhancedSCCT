#pragma once

// Called on the game thread when this copy starts or stops hosting a co-op session, with UPnP on or off.
using HostingListener = void (*)(bool hosting);

void UPnP_AddHostingListener(HostingListener listener);
