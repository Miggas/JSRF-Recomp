/* port/include/xtl.h -- what the Xbox titles get from <xtl.h>, for the native port: Win32 from the
   toolchain's headers, the Xbox Direct3D, DirectSound and runtime from ours. No XDK. */
#ifndef PORT_XTL_H
#define PORT_XTL_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
#include "xbox/xd3d8.h"
#include "xbox/xdsound.h"
#include "xbox/xapi.h"
#endif
