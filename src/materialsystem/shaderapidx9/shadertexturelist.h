// Stable texture slots exposed as positive 32-bit IDs. Zero stays invalid.
#ifndef SHADERTEXTURELIST_H
#define SHADERTEXTURELIST_H
#include "tier1/utllinkedlist.h"

template<class T> class CShaderTextureList
{
public:
    explicit CShaderTextureList(int growSize = 32) : m_Slots(growSize) {}
    static int InvalidIndex() { return 0; }
    int AddToTail() { return ToHandle(m_Slots.AddToTail()); }
    int Head() const { return ToHandle(m_Slots.Head()); }
    int Next(int handle) const { return ToHandle(m_Slots.Next(handle - 1)); }
    bool IsValidIndex(int handle) const { return handle > 0 && m_Slots.IsValidIndex(handle - 1); }
    T &operator[](int handle) { Assert(IsValidIndex(handle)); return m_Slots[handle - 1]; }
    const T &operator[](int handle) const { Assert(IsValidIndex(handle)); return m_Slots[handle - 1]; }
    int Count() const { return m_Slots.Count(); }
    void Purge() { m_Slots.Purge(); }
private:
    static int ToHandle(int index)
    { return index == CUtlBlockLinkedList<T, int>::InvalidIndex() ? InvalidIndex() : index + 1; }
    CUtlBlockLinkedList<T, int> m_Slots;
};
#endif
