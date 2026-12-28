/* A bell one thread can ring to wake another. Ringing never waits, so the sound's thread may do it. */
#pragma once
#if defined(__APPLE__)
#include <dispatch/dispatch.h>
class Bell { dispatch_semaphore_t s = dispatch_semaphore_create(0); public: ~Bell() { dispatch_release(s); } void ring() { dispatch_semaphore_signal(s); } bool wait(int ms) { return dispatch_semaphore_wait(s, ms < 0 ? DISPATCH_TIME_FOREVER : dispatch_time(DISPATCH_TIME_NOW, (int64_t)ms * 1000000)) == 0; } };
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
class Bell { HANDLE s = CreateSemaphoreW(nullptr, 0, 0x7fffffff, nullptr); public: ~Bell() { CloseHandle(s); } void ring() { ReleaseSemaphore(s, 1, nullptr); } bool wait(int ms) { return WaitForSingleObject(s, ms < 0 ? INFINITE : (DWORD)ms) == WAIT_OBJECT_0; } };
#else
#include <cerrno>
#include <ctime>
#include <semaphore.h>
class Bell { sem_t s; public: Bell() { sem_init(&s, 0, 0); } ~Bell() { sem_destroy(&s); } void ring() { sem_post(&s); } bool wait(int ms) { if (ms < 0) { while (sem_wait(&s) && errno == EINTR) {} return true; } timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += (long)(ms % 1000) * 1000000; t.tv_sec += ms / 1000 + t.tv_nsec / 1000000000; t.tv_nsec %= 1000000000; int r; while ((r = sem_timedwait(&s, &t)) && errno == EINTR) {} return r == 0; } };
#endif
