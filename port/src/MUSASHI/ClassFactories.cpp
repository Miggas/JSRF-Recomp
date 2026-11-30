/* port/src/MUSASHI/ClassFactories.cpp -- QueryInterface of the class factories other than the event
   factory's. In the original they are one library body (0x00179350) that the linker gave every
   factory's vtable; the decomp defines it once, for CEventFactory. With the Itanium ABI a class's
   vtable is made where its first out-of-line virtual function is defined, and that is QueryInterface
   for these seven, so each gets a definition here that runs the shared body (the classes have the
   same layout up to what it touches: the vtable's AddRef and the outer object). */
#include "../../jet2/src/MUSASHI/EventFactory.hpp"
#include "../../jet2/src/MUSASHI/CInputClassFactory.hpp"
#include "../../jet2/src/MUSASHI/StreamFactory.hpp"
#include "../../jet2/src/MUSASHI/CManagerFactory.hpp"
#include "../../jet2/src/MUSASHI/CWave.hpp"

#define SHARED_QUERY_INTERFACE(Class) \
	HRESULT __stdcall Class::QueryInterface(const IID * riid, void * * ppvObject) { \
		return ((CEventFactory *)(void *)this)->CEventFactory::QueryInterface(riid, ppvObject); \
	}

SHARED_QUERY_INTERFACE(CInputClassFactory)
SHARED_QUERY_INTERFACE(CStreamFactory)
SHARED_QUERY_INTERFACE(CManagerFactory)
SHARED_QUERY_INTERFACE(CMemoryStreamFactory)
