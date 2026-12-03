#ifndef DATACACHE_CACHELOOKUP_H
#define DATACACHE_CACHELOOKUP_H

#include "datacache/idatacache.h"
#include "tier1/utlhash.h"
#include "tier1/generichash.h"

// Store the complete client ID and compare it after hashing. Client IDs may
// contain pointers, so a 32-bit hash alone cannot identify an item on LP64.
class CDataCacheKeyLookup
{
    struct Entry { DataCacheClientID_t id; DataCacheHandle_t handle; };
    static bool Equal(const Entry &a, const Entry &b) { return a.id == b.id; }
    static unsigned int Hash(const Entry &entry) { return HashBlock(&entry.id, sizeof(entry.id)); }
    CUtlHash<Entry> entries;
public:
    CDataCacheKeyLookup() : entries(1024, 0, 0, Equal, Hash) {}
    DataCacheHandle_t Find(DataCacheClientID_t id) const
    {
        Entry key = {id, DC_INVALID_HANDLE};
        UtlHashHandle_t found = entries.Find(key);
        return found == entries.InvalidHandle() ? DC_INVALID_HANDLE : entries[found].handle;
    }
    bool Insert(DataCacheClientID_t id, DataCacheHandle_t handle)
    {
        Entry entry = {id, handle};
        bool inserted = false;
        entries.Insert(entry, &inserted);
        return inserted;
    }
    bool Remove(DataCacheClientID_t id)
    {
        Entry key = {id, DC_INVALID_HANDLE};
        UtlHashHandle_t found = entries.Find(key);
        if (found == entries.InvalidHandle()) return false;
        entries.Remove(found);
        return true;
    }
};
#endif
