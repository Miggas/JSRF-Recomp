/* port/src/MUSASHI/ClassFactorySound.cpp -- the shared QueryInterface for CSoundFactory and CStreamSoundFactory (see ClassFactories.cpp; their headers
   clash with the others in one unit). */
#include "../../jet2/src/MUSASHI/EventFactory.hpp"
#include "../../jet2/src/MUSASHI/SoundSystemFactory.hpp"
#include "../../jet2/src/MUSASHI/CStreamSound.hpp"

#define SHARED_QUERY_INTERFACE(Class) \
	HRESULT __stdcall Class::QueryInterface(const IID * riid, void * * ppvObject) { \
		return ((CEventFactory *)(void *)this)->CEventFactory::QueryInterface(riid, ppvObject); \
	}

SHARED_QUERY_INTERFACE(CSoundFactory)
SHARED_QUERY_INTERFACE(CStreamSoundFactory)
