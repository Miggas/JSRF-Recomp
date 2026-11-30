/* port/host/xbox_data.cpp -- data the game takes from the Xbox libraries besides Direct3D's (which the
   library itself defines): the device type tables and the interface ids. */
#include <xtl.h>

extern "C" {

XPP_DEVICE_TYPE XDEVICE_TYPE_GAMEPAD_TABLE;
XPP_DEVICE_TYPE XDEVICE_TYPE_MEMORY_UNIT_TABLE;
XPP_DEVICE_TYPE XDEVICE_TYPE_VOICE_MICROPHONE_TABLE;
XPP_DEVICE_TYPE XDEVICE_TYPE_VOICE_HEADPHONE_TABLE;

__declspec(selectany) const GUID GUID_NULL = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
__declspec(selectany) const IID IID_IUnknown = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
__declspec(selectany) const IID IID_IClassFactory = { 0x00000001, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

}
