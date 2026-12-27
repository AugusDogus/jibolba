#pragma once
// One test calls functions of the game many times with other input. Each call runs in the console's program and here, and everything that both can
// have written is compared: the result, all objects of the test, and the objects that the function allocated and made reachable.
//
//   TEST(Quaternions)
//   {
//       Quat* a = t.Put(t.Rotation());           // objects of a test come from New or Put, so that the console gets a copy of them
//       Quat* out = t.New<Quat>();
//       CALL(Quat__Multiply, a, a, out);         // the results that stay are those of this side
//   }
//
// A class needs a line in types.txt. A member function is called with METHOD. How results are judged is written at Case::Judge.
#include "console.h"
#include "console_types.h"
#include "math/quat.h"
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

struct FunctionStats {
    int calls = 0;
    int equal = 0;                  // to the last bit
    int close = 0;                  // within kClose
    int rounding = 0;               // explained by other rounding of the console's own arithmetic
    int bad = 0;
    int spoiled = 0;                // see Case::sSpoil
    double worst = 0;               // the largest relative difference that was still close
    std::string example;            // the first bad call
};

template <class P> struct HeldArgument { P value; P* p; HeldArgument(P v) : value(v), p(&value) {} HeldArgument(const HeldArgument& o) : value(o.value), p(&value) {} };
template <class T> struct HeldArgument<T&> { T* p; HeldArgument(T& v) : p(&v) {} };

class Case {
public:
    Case(const char* test, unsigned number, bool print);
    ~Case();

    // ---- Input. The same number of the same test always gives the same.
    U32 Bits();
    bool Chance(int n) { return Bits() % n == 0; }              // one of n times
    int Int(int low, int high) { return low + (int)(Bits() % (U32)(high - low + 1)); }
    float Range(float low, float high);                         // now and then exactly low, high, 0 or 1
    Vec3f Vector(float size) { float x = Range(-size, size), y = Range(-size, size), z = Range(-size, size); return Vec3f(x, y, z); }
    Vec3f Unit();
    Quat Rotation();
    Mtx33 Turn();
    Mtx44 Place(float size);                                    // a rotation and a position

    // ---- Objects. All begin with zeros.
    template <class T> T* New(int count = 1)
    {
        T* p = (T*)Room(sizeof(T) * count);
        Add(p, ConsoleTypeOf<T>(), count, typeid_name<T>());
        return p;
    }
    template <class T> T* Put(const T& value) { T* p = New<T>(); memcpy((void*)p, (const void*)&value, sizeof(T)); return p; }
    template <class T, class... A> T* Make(A... arguments)      // with its constructor
    {
        T* p = new (Room(sizeof(T))) T(arguments...);
        Add(p, ConsoleTypeOf<T>(), 1, typeid_name<T>());
        return p;
    }
    // A structure that ends with an array of one element, with room for count of them.
    template <class T, class E> T* NewWithArray(int count)
    {
        T* p = (T*)Room(sizeof(T) + sizeof(E) * (count - 1));
        Add(p, ConsoleTypeOf<T>(), 1, typeid_name<T>(), ConsoleTypeOf<E>(), count - 1);
        return p;
    }
    char* Text(const char* text, int room = 0);
    // A variable of the game, by its name on the console.
    template <class T> void Global(const char* name, T* p, int count = 1) { AddGlobal(name, p, ConsoleTypeOf<T>(), count, typeid_name<T>()); }
    // Random numbers for all members but pointers: floats up to size, integers from 0 to most.
    template <class T> void Fill(T* p, float size, int most, int count = 1) { FillMembers(p, ConsoleTypeOf<T>(), count, size, most); }
    // A function of the game whose address is an argument or a member.
    template <class F> F Function(const char* name, F f) { AddFunction(name, (void*)f); return f; }

    // ---- With a level (LEVEL_TEST). Both sides have loaded it, and the objects of the game stay where they are: a pointer to one is only compared
    // with null, unless its class is followed.
    // The object of the game here is the one that the console's variable points to.
    template <class T> T* Same(const char* variable, T* here, int offsetThere = 0) { AddSame(variable, here, offsetThere); return here; }
    // Says whether a search has found something. A test whose searches never do is worth nothing and fails.
    void Found(bool something) { sSearches++; sFound += something; }
    template <class T> void Follow() { mFollowed.push_back(ConsoleTypeOf<T>()); }

    // ---- Made-up arguments, for functions that only read and write members: by the type of the argument. Objects are filled at random: floats up to 10,
    // integers from 0 to 3, and their pointers lead to other such objects, `levels` deep, then they are null.
    template <class R, class... P> void Any(const char* name, int levels, R (*function)(P...))
    {
        mLevels = levels;
        std::tuple<HeldArgument<P>...> values { HeldArgument<P>(Argument<P>())... };
        std::apply([&](auto&... v) { Call(name, function, static_cast<P>(*v.p)...); }, values);
    }
    template <class C, class R, class... P, class N> void AnyMethod(const char* name, int levels, R (C::*function)(P...), N call)
    {
        mLevels = levels;
        C* self = Object<C>();
        std::tuple<HeldArgument<P>...> values { HeldArgument<P>(Argument<P>())... };
        std::apply([&](auto&... v) { Method(name, function, call, self, static_cast<P>(*v.p)...); }, values);
    }
    template <class C, class R, class... P, class N> void AnyMethod(const char* name, int levels, R (C::*)(P...) const, N call) { AnyMethod(name, levels, (R (C::*)(P...))0, call); }
    template <class T> T* Object()
    {
        T* p;
        if constexpr (std::is_same_v<T, char>) return AnyText();
        else if constexpr (std::is_same_v<T, Quat>) p = Put(Rotation());
        else if constexpr (std::is_same_v<T, Mtx44>) p = Put(Place(20));
        else if constexpr (std::is_same_v<T, Mtx33>) p = Put(Turn());
        else if constexpr (std::is_same_v<T, Mat33>) { p = New<Mat33>(); *(Mtx33*)p = Turn(); }
        else {
            int count = sizeof(T) <= 64 ? 4 : 1;
            p = New<T>(count);
            FillMembers(p, ConsoleTypeOf<T>(), count, 10, 3);
            Grow(mBlocks.size() - 1);
        }
        return p;
    }

    // ---- Calls
    template <class R, class... P, class... A> R Call(const char* name, R (*function)(P...), A&&... arguments)
    {
        static_assert(sizeof...(P) == sizeof...(A), "another number of arguments");
        std::tuple<P...> values((P)arguments...);
        return Both<R>(name, [&] { return std::apply([&](auto&&... v) -> R { return function(std::forward<P>(v)...); }, values); }, values);
    }
    // call: calls exactly this function with the object, also if a derived class has another one.
    template <class R, class C, class... P, class N, class S, class... A> R Method(const char* name, R (C::*)(P...), N call, S* self, A&&... arguments)
    {
        static_assert(sizeof...(P) == sizeof...(A), "another number of arguments");
        std::tuple<S*, P...> values(self, (P)arguments...);
        return Both<R>(name, [&] { return std::apply([&](S* object, auto&&... rest) -> R { return call(object, std::forward<P>(rest)...); }, values); }, values);
    }
    template <class R, class C, class... P, class N, class S, class... A> R Method(const char* name, R (C::*)(P...) const, N call, S* self, A&&... arguments)
    {
        return Method(name, (R (C::*)(P...))0, call, self, std::forward<A>(arguments)...);
    }

    // For what the console cannot be asked: `what` counts as a function whose result has to be `wanted`, within kClose.
    void Expect(const char* what, double value, double wanted);

    static std::map<std::string, FunctionStats> sStats;
    static int sSearches, sFound;
    static bool sZeros;                                         // many floats of the input are 0 or equal to an earlier one: 0 / 0, points on each other, edges without a length
    static bool sSpoil;                                         // to test the comparison itself: changes one value that this side has, after each call
    static const char* sRunning;                                // for the message after a crash
    static unsigned sRunningNumber;

private:
    struct Block {
        char* here;
        U32 there;
        const ConsoleType* type;
        int count;
        std::string name;
        bool inHeap;                                            // it is a block of the heap, so it can be freed
        bool compared;                                          // false for an argument by value, which the function may change
    };
    // A value that is not the same: member k of an element of a block, or the result (block -1).
    struct Difference { int block; int element; const ConsoleMember* member; int k; const char* here; bool wrong; };
    // The console's blocks before or after a call, and what it returned.
    struct Snapshot { std::vector<std::vector<U8>> blocks; Console::CallInfo call; };

    template <class T> static const char* typeid_name() { const ConsoleType* type = ConsoleTypeOf<T>(); return type ? type->name : "object"; }
    bool Freed(const Block& block) const;
    void* Room(size_t size);
    void Add(void* here, const ConsoleType* type, int count, const char* name, const ConsoleType* tail = 0, int tailCount = 0, bool inHeap = true);
    void AddGlobal(const char* symbol, void* here, const ConsoleType* type, int count, const char* name);
    void AddSame(const char* variable, void* here, int offsetThere);
    std::vector<const ConsoleType*> mFollowed;
    void AddFunction(const char* symbol, void* here);
    void FillMembers(void* p, const ConsoleType* type, int count, float size, int most);

    bool ToConsole(const void* here, U32* there);
    template <class P> P Argument()
    {
        using T = std::remove_cv_t<std::remove_reference_t<P>>;
        if constexpr (std::is_reference_v<P>) return *Object<T>();
        else if constexpr (std::is_pointer_v<P>) {
            using E = std::remove_cv_t<std::remove_pointer_t<P>>;
            if constexpr (std::is_void_v<E> || std::is_function_v<E>) return nullptr;
            else return Object<E>();
        }
        else if constexpr (std::is_floating_point_v<P>) return Range(-10, 10);
        else if constexpr (std::is_arithmetic_v<P> || std::is_enum_v<P>) return (P)Int(0, 3);
        else return *Object<T>();
    }
    char* AnyText();
    void Grow(size_t block);
    int mLevels = 1;

    U32 PointerToConsole(const void* here, bool text, const ConsoleType* target, const char* where);
    void Write(size_t block);
    Snapshot Take() const;
    void Restore(const Snapshot& s);
    void Nudge();
    bool SamePointer(const char* here, U32 there, const ConsoleMember& m);
    void Compare(int block, int element, const ConsoleMember* m, const U8* there, const char* here, std::vector<Difference>* out);
    std::string Where(const Difference& d) const;
    void Print(const char* title);

    void Begin(const char* name);
    void PassWord(U32 word);
    void PassFloat(double value);
    template <class V, size_t... I> void PassAll(V& values, std::index_sequence<I...>) { (Pass<std::tuple_element_t<I, V>>(std::get<I>(values)), ...); }
    template <class T> void Pass(std::remove_reference_t<T>& value)
    {
        if constexpr (std::is_reference_v<T>) {
            using C = std::remove_cv_t<std::remove_reference_t<T>>;
            U32 there;
            if (!ToConsole(&value, &there)) { Add((void*)&value, ConsoleTypeOf<C>(), 1, "argument", 0, 0, false); there = mBlocks.back().there; }
            PassWord(there);
        } else if constexpr (std::is_pointer_v<T>) PassWord(PointerToConsole((const void*)value, IsText<T>(), TargetOf<T>() ? TargetOf<T>()() : 0, "an argument"));
        else if constexpr (std::is_floating_point_v<T>) PassFloat(value);
        else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) PassWord((U32)value);
        else { Add(&value, ConsoleTypeOf<T>(), 1, "argument", 0, 0, false); mBlocks.back().compared = false; PassWord(mBlocks.back().there); }       // a class by value: the address of a copy
    }
    bool RunConsole();
    // Compares. A value is good if it is equal, or a float whose relative difference is below kClose. Anything else can still come from rounding: the
    // console's code computes in another order and with fused multiplications. So its program runs again, without fused multiplications, with its
    // arithmetic rounded up, down and towards zero, and with the last bit of its input changed. What lies in the range of these results is counted under "rounding", what does not is bad.
    void Judge(const void* result, const ConsoleType* type);
    void Bad(const std::string& text);
    bool Spoil();

    template <class R, class N, class V> R Both(const char* name, N native, V& values)
    {
        Begin(name);
        size_t blocks = mBlocks.size();
        if constexpr (std::is_void_v<R>) {
            PassAll(values, std::make_index_sequence<std::tuple_size_v<V>>());
            if (RunConsole()) { native(); Judge(0, 0); }
            Forget(blocks);
        } else {
            constexpr bool byAddress = std::is_class_v<R>;
            static_assert(!byAddress || sizeof(R) > 8, "small classes come back in registers");
            alignas(16) char room[sizeof(R)] = {};
            if constexpr (byAddress) { Add(room, ConsoleTypeOf<R>(), 1, "result", 0, 0, false); PassWord(mBlocks.back().there); }
            PassAll(values, std::make_index_sequence<std::tuple_size_v<V>>());
            if (!RunConsole()) { Forget(blocks); return R(); }
            R r = native();
            memcpy(room, (const void*)&r, sizeof(R));
            Judge(byAddress ? 0 : room, byAddress ? 0 : ConsoleTypeOf<R>());
            Forget(blocks);
            return r;
        }
    }
    void Forget(size_t blocks);

    unsigned long long mState;
    unsigned mNumber;
    float mLast = 0;                                            // see sZeros
    const char* mTest;
    bool mPrint;
    U32 mBlocksEnd = Console::kBlocks;
    std::vector<Block> mBlocks;
    std::map<const void*, U32> mFunctions;
    std::map<const char*, size_t> mPlaces;                      // start of a block here: its number
    std::map<U32, size_t> mPlacesThere;
    std::map<const void*, U32> mTexts;                          // constant text of the program here: its copy there
    std::vector<void*> mRooms;
    FunctionStats* mStats = 0;
    Console::CallInfo mCall;
    Snapshot mBefore, mAfter;
    U32 mHeapStart = 0;                                         // of the console, before the call
};

struct FunctionTest {
    const char* name;
    void (*run)(Case& t);
    bool level;                 // needs one
    bool any;                   // made-up arguments: a tenth of the inputs is enough, their objects are large
    FunctionTest* next;
    static FunctionTest* sFirst;
    FunctionTest(const char* n, void (*r)(Case&), bool a = false, bool l = false) : name(n), run(r), level(l), any(a), next(sFirst) { sFirst = this; }
};
#define TEST(name) static void Test_##name(Case& t); static FunctionTest sTest_##name(#name, Test_##name); static void Test_##name(Case& t)
#define LEVEL_TEST(name) static void Test_##name(Case& t); static FunctionTest sTest_##name(#name, Test_##name, false, true); static void Test_##name(Case& t)
#define CALL(function, ...) t.Call(#function, function __VA_OPT__(,) __VA_ARGS__)
// The function Class::Function, which the console's program calls Class__Function.
#define METHOD(Class, Function, object, ...) METHOD_NAMED(#Class "__" #Function, Class, Function, object __VA_OPT__(,) __VA_ARGS__)
#define METHOD_NAMED(name, Class, Function, object, ...) \
    t.Method(name, &Class::Function, [](auto* o, auto&&... a) -> decltype(auto) { return o->Class::Function(std::forward<decltype(a)>(a)...); }, object __VA_OPT__(,) __VA_ARGS__)
// A test of one function with made-up arguments, see Case::Any.
#define ANY(levels, function) static void Any_##function(Case& t) { t.Any(#function, levels, function); } static FunctionTest sAny_##function(#function, Any_##function, true);
#define ANY_METHOD(levels, Class, Function) \
    static void Any_##Class##__##Function(Case& t) \
    { \
        t.AnyMethod<Class>(#Class "__" #Function, levels, &Class::Function, [](auto* o, auto&&... a) -> decltype(auto) { return o->Class::Function(std::forward<decltype(a)>(a)...); }); \
    } \
    static FunctionTest sAny_##Class##__##Function(#Class "__" #Function, Any_##Class##__##Function, true);
