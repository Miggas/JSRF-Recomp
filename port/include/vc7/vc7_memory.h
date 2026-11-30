// port/include/vc7/vc7_memory.h -- the pieces <vector>, <list> and <string> share: an empty
// allocator and the construct/destroy helpers. The containers keep the member layout of the
// Dinkumware library of Visual C++ 7 (an empty allocator word first), which the game's
// structures were laid out around.
#ifndef PORT_VC7_MEMORY_H
#define PORT_VC7_MEMORY_H
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <new>
namespace std {
template<class T> struct allocator {
	typedef T value_type; typedef T *pointer; typedef const T *const_pointer;
	typedef T &reference; typedef const T &const_reference;
	typedef size_t size_type; typedef ptrdiff_t difference_type;
	template<class U> struct rebind { typedef allocator<U> other; };
	allocator() {}
	template<class U> allocator(const allocator<U> &) {}
	T *allocate(size_type n) { return (T *)::operator new(n * sizeof(T)); }
	void deallocate(T *p, size_type) { ::operator delete(p); }
	void construct(T *p, const T &v) { ::new ((void *)p) T(v); }
	void destroy(T *p) { p->~T(); }
};
template<class A, class B> inline bool operator==(const allocator<A> &, const allocator<B> &) { return true; }
template<class A, class B> inline bool operator!=(const allocator<A> &, const allocator<B> &) { return false; }

// What the empty allocator occupies in a container: one aligned word, as in VC7.
struct _Alloc_word { int _Unused; };

template<class T> inline void swap(T &a, T &b) { T t(a); a = b; b = t; }
template<class It, class Out> inline Out copy(It first, It last, Out dest) {
	for (; first != last; ++dest, ++first) *dest = *first;
	return dest;
}
template<class It, class Out> inline Out copy_backward(It first, It last, Out dest) {
	while (first != last) *--dest = *--last;
	return dest;
}
template<class It, class T> inline void fill(It first, It last, const T &v) { for (; first != last; ++first) *first = v; }
template<class T> inline const T &min(const T &a, const T &b) { return b < a ? b : a; }
template<class T> inline const T &max(const T &a, const T &b) { return a < b ? b : a; }

struct input_iterator_tag {};
struct output_iterator_tag {};
struct forward_iterator_tag : input_iterator_tag {};
struct bidirectional_iterator_tag : forward_iterator_tag {};
struct random_access_iterator_tag : bidirectional_iterator_tag {};
}
#endif
