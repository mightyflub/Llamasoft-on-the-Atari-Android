// Windows: logs unhandled exceptions (code, address, a stack walk) as module offsets, for llvm-symbolizer:
//   llvm-symbolizer --obj=llamatron.exe 0x140000000+<offset>
#include "crash.h"

static const char* volatile g_crash_stage = "start";

CrashScope::CrashScope(const char* stage) : was(g_crash_stage) { g_crash_stage = stage; }
CrashScope::~CrashScope() { g_crash_stage = was; }

#ifdef _WIN32
#include <windows.h>

#include "log.h"

namespace {

void Describe(DWORD64 addr, char* out, size_t n) {
  HMODULE mod = nullptr;
  char name[MAX_PATH] = "?";
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         reinterpret_cast<LPCSTR>(addr), &mod)) {
    GetModuleFileNameA(mod, name, MAX_PATH);
    const char* base = strrchr(name, '\\');
    snprintf(out, n, "%s+0x%llX", base ? base + 1 : name, (unsigned long long)(addr - reinterpret_cast<DWORD64>(mod)));
  } else {
    snprintf(out, n, "0x%llX", (unsigned long long)addr);
  }
}

LONG WINAPI Filter(EXCEPTION_POINTERS* ep) {
  char where[MAX_PATH + 32];
  Describe(reinterpret_cast<DWORD64>(ep->ExceptionRecord->ExceptionAddress), where, sizeof(where));
  LOG("CRASH: exception 0x%08lX at %s", ep->ExceptionRecord->ExceptionCode, where);
  CONTEXT ctx = *ep->ContextRecord;
  for (int i = 0; i < 32; ++i) {
    DWORD64 image = 0;
    PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(ctx.Rip, &image, nullptr);
    if (!fn) {  // leaf function
      ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
      ctx.Rsp += 8;
    } else {
      void* handler_data;
      DWORD64 frame;
      RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, ctx.Rip, fn, &ctx, &handler_data, &frame, nullptr);
    }
    if (!ctx.Rip) break;
    Describe(ctx.Rip, where, sizeof(where));
    LOG("  #%d %s", i, where);
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void InstallCrashHandler() { SetUnhandledExceptionFilter(Filter); }

void SetCrashFile(const std::string&) {}
void CrashStage(const char* stage) { g_crash_stage = stage; }
void CrashNote(const char*) {}

#else
// Elsewhere (Android, Linux): a signal handler writes what it can to a file (the signal, the faulting address, what
// the app was doing, a stack as module offsets), read at the next start (main.cpp) - the player can't run adb.
//   llvm-symbolizer --obj=libmain.so <offset>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <unwind.h>

#include <cstdio>
#include <cstring>
#include <exception>
#include <typeinfo>

#include <cxxabi.h>

namespace {

char g_path[1024] = "";
char g_note[128] = "";
char g_why[400] = "";   // an uncaught C++ exception's type and what(), set before std::terminate aborts
int g_fd = -1;

void Put(const char* text) {
  if (g_fd >= 0) (void)!write(g_fd, text, strlen(text));
}

void PutAddr(const char* label, uintptr_t pc) {
  char line[600];
  Dl_info info{};
  if (pc && dladdr(reinterpret_cast<void*>(pc), &info) && info.dli_fname) {
    const char* base = strrchr(info.dli_fname, '/');
    snprintf(line, sizeof line, "%s%s+0x%zx%s%s\n", label, base ? base + 1 : info.dli_fname,
             size_t(pc - reinterpret_cast<uintptr_t>(info.dli_fbase)), info.dli_sname ? " " : "",
             info.dli_sname ? info.dli_sname : "");
  } else {
    snprintf(line, sizeof line, "%s0x%zx\n", label, size_t(pc));
  }
  Put(line);
}

struct Walk {
  int n = 0;
};

_Unwind_Reason_Code Step(_Unwind_Context* ctx, void* arg) {
  auto* w = static_cast<Walk*>(arg);
  const uintptr_t pc = _Unwind_GetIP(ctx);
  if (!pc || w->n >= 40) return _URC_END_OF_STACK;
  char label[16];
  snprintf(label, sizeof label, "  #%d ", w->n++);
  PutAddr(label, pc);
  return _URC_NO_REASON;
}

void Handler(int sig, siginfo_t* si, void* uc) {
  g_fd = open(g_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  char line[300];
  snprintf(line, sizeof line, "signal %d (%s) at address %p\nwhile: %s\n%s\n", sig, strsignal(sig),
           si ? si->si_addr : nullptr, g_crash_stage, g_note);
  Put(line);
  if (g_why[0]) Put(g_why);
#if defined(__aarch64__)
  PutAddr("pc ", static_cast<ucontext_t*>(uc)->uc_mcontext.pc);
#elif defined(__x86_64__) && defined(REG_RIP)
  PutAddr("pc ", static_cast<ucontext_t*>(uc)->uc_mcontext.gregs[REG_RIP]);
#else
  (void)uc;
#endif
  Walk w;
  _Unwind_Backtrace(Step, &w);
  if (g_fd >= 0) close(g_fd);
  signal(sig, SIG_DFL);
  raise(sig);
}

// An exception nobody caught: name it (type, what()) before the abort the signal handler reports.
[[noreturn]] void Terminate() {
  const char* type = "unknown";
  if (std::type_info* t = abi::__cxa_current_exception_type()) type = t->name();
  snprintf(g_why, sizeof g_why, "uncaught exception %s\n", type);
  try {
    if (auto e = std::current_exception()) std::rethrow_exception(e);
  } catch (const std::exception& e) {
    snprintf(g_why, sizeof g_why, "uncaught exception %s: %s\n", type, e.what());
  } catch (...) {
  }
  abort();
}

}  // namespace

void InstallCrashHandler() {
  std::set_terminate(Terminate);
  static char stack[64 * 1024];
  stack_t ss{};
  ss.ss_sp = stack;
  ss.ss_size = sizeof stack;
  sigaltstack(&ss, nullptr);
  struct sigaction sa{};
  sa.sa_sigaction = Handler;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigemptyset(&sa.sa_mask);
  for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(sig, &sa, nullptr);
}

void SetCrashFile(const std::string& path) { snprintf(g_path, sizeof g_path, "%s", path.c_str()); }
void CrashStage(const char* stage) { g_crash_stage = stage; }
void CrashNote(const char* note) { snprintf(g_note, sizeof g_note, "%s", note); }
#endif
