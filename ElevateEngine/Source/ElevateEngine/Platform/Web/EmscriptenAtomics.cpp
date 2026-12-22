//#ifdef EE_PLATFORM_WEB
//
//#include <cstdint>
//#include <cstring>
//#include <emscripten.h>
//
//#define EE_ATOMIC_OPS(NAME, T) \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_load_##NAME(const void* addr) \
//	{ \
//		return __atomic_load_n(static_cast<const T*>(addr), __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_store_##NAME(void* addr, T val) \
//	{ \
//		__atomic_store_n(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//		return val; \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_exchange_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_exchange_n(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_cas_##NAME(void* addr, T oldVal, T newVal) \
//	{ \
//		__atomic_compare_exchange_n(static_cast<T*>(addr), &oldVal, newVal, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); \
//		return oldVal; /* holds the value that was in memory before the operation */ \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_add_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_fetch_add(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_sub_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_fetch_sub(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_and_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_fetch_and(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_or_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_fetch_or(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	} \
//	extern "C" EMSCRIPTEN_KEEPALIVE T emscripten_atomic_xor_##NAME(void* addr, T val) \
//	{ \
//		return __atomic_fetch_xor(static_cast<T*>(addr), val, __ATOMIC_SEQ_CST); \
//	}
//
//EE_ATOMIC_OPS(u8, uint8_t)
//EE_ATOMIC_OPS(u16, uint16_t)
//EE_ATOMIC_OPS(u32, uint32_t)
//EE_ATOMIC_OPS(u64, uint64_t)
//
//#undef EE_ATOMIC_OPS
//
//// Floating point load/store go through the integer representation.
//extern "C" EMSCRIPTEN_KEEPALIVE float emscripten_atomic_load_f32(const void* addr)
//{
//	uint32_t bits = __atomic_load_n(static_cast<const uint32_t*>(addr), __ATOMIC_SEQ_CST);
//	float f;
//	std::memcpy(&f, &bits, sizeof(f));
//	return f;
//}
//
//extern "C" EMSCRIPTEN_KEEPALIVE float emscripten_atomic_store_f32(void* addr, float val)
//{
//	uint32_t bits;
//	std::memcpy(&bits, &val, sizeof(bits));
//	__atomic_store_n(static_cast<uint32_t*>(addr), bits, __ATOMIC_SEQ_CST);
//	return val;
//}
//
//extern "C" EMSCRIPTEN_KEEPALIVE double emscripten_atomic_load_f64(const void* addr)
//{
//	uint64_t bits = __atomic_load_n(static_cast<const uint64_t*>(addr), __ATOMIC_SEQ_CST);
//	double d;
//	std::memcpy(&d, &bits, sizeof(d));
//	return d;
//}
//
//extern "C" EMSCRIPTEN_KEEPALIVE double emscripten_atomic_store_f64(void* addr, double val)
//{
//	uint64_t bits;
//	std::memcpy(&bits, &val, sizeof(bits));
//	__atomic_store_n(static_cast<uint64_t*>(addr), bits, __ATOMIC_SEQ_CST);
//	return val;
//}
//
//extern "C" EMSCRIPTEN_KEEPALIVE void emscripten_atomic_fence(void)
//{
//	__atomic_thread_fence(__ATOMIC_SEQ_CST);
//}
//
//extern "C" EMSCRIPTEN_KEEPALIVE int emscripten_atomics_is_lock_free(int width)
//{
//	return (width == 1 || width == 2 || width == 4 || width == 8) ? 1 : 0;
//}
//
//#endif // EE_PLATFORM_WEB