#ifndef PORT_SCRIPT_LIST_H
#define PORT_SCRIPT_LIST_H
// Lists of the scripts whose items are pointers, kept as cells (port/script_cell.h). Included by game/array.h.
// A function of the game fills an array of pointers for a list of a script: it gets one of its own, whose items go into the list as cells.
template <class T> struct ListFiller {
    Array<T*> found;
    Array<int>* list;
    ListFiller(Array<int>* list) : found(64, 8), list(list) { found.count = 0; }
    Array<T*>* Pointers() { return &found; }
    ~ListFiller() { for (int i = 0; i < found.count; i++) list->Add(ScriptCell__From(found[i])); }
};
// A list of a script whose items are pointers.
template <class T> struct CellArray : Array<int> {
    typedef Array<int> Cells;
    void Add(T* p) { Cells::Add(ScriptCell__From(p)); }
    T* operator[](int i) const { return (T*)ScriptCell__Pointer(this->data[i]); }
};
#define LIST_OF(T) CellArray<T>
#define ARRAY_FROM_LIST(T, list) (ListFiller<T>((Array<int>*)(list)).Pointers())
#endif
