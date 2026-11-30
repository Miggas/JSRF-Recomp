/* port/src/MUSASHI/ClassFactoryThread.cpp -- the shared QueryInterface for CThreadFactory (see ClassFactories.cpp; its header
   clashes with the others in one unit). */
#include "../../jet2/src/MUSASHI/EventFactory.hpp"
#include "../../jet2/src/MUSASHI/ThreadFactory.hpp"

#define SHARED_QUERY_INTERFACE(Class) \
	HRESULT __stdcall Class::QueryInterface(const IID * riid, void * * ppvObject) { \
		return ((CEventFactory *)(void *)this)->CEventFactory::QueryInterface(riid, ppvObject); \
	}

SHARED_QUERY_INTERFACE(CThreadFactory)
