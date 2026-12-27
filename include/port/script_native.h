#ifndef PORT_SCRIPT_NATIVE_H
#define PORT_SCRIPT_NATIVE_H
// The script machine calls every native function with three arguments: the actor, the thread and the value it was registered with. Most of them
// take only the first two, one or none, and some return a number that nobody reads. The console does not mind; other systems (WebAssembly,
// control flow checks) stop at a call through another type. So the table holds an entry of the machine's own type for each function,
// which the compiler makes from the declaration of the function. A declaration that fits none of these does not compile.
struct ts_Actor;
template <class Function, Function function> struct NativeEntry;
template <class R, R (*function)()> struct NativeEntry<R (*)(), function> {
    static void Call(ts_Actor*, int, ArgValue) { function(); }
};
template <class R, R (*function)(ts_Actor*)> struct NativeEntry<R (*)(ts_Actor*), function> {
    static void Call(ts_Actor* ts, int, ArgValue) { function(ts); }
};
template <class R, R (*function)(ts_Actor*, int)> struct NativeEntry<R (*)(ts_Actor*, int), function> {
    static void Call(ts_Actor* ts, int thread, ArgValue) { function(ts, thread); }
};
template <class R, class T, R (*function)(ts_Actor*, int, T*)> struct NativeEntry<R (*)(ts_Actor*, int, T*), function> {
    static void Call(ts_Actor* ts, int thread, ArgValue owner) { function(ts, thread, (T*)owner); }
};
#define PORT_NATIVE(function) ((void*)NativeEntry<__typeof__(&function), &function>::Call)
#endif
