#pragma once

// Editor-local snapshots use each library's native writer. No undo files are
// created in a project, and a failed read never advances the document cursor.
class CLibraryHistory
{
    struct Snapshot
    {
        xr_vector<u8> Bytes;
        u64 Revision;
    };

    xr_deque<Snapshot> Entries;
    size_t Cursor = 0;
    size_t Used = 0;
    u64 NextRevision = 1;
    u64 SavedRevision = 0;

public:
    bool Pending = false;

    void Clear()
    {
        Entries.clear();
        Cursor = Used = 0;
        SavedRevision = 0;
        Pending = false;
    }

    bool Dirty() const
    {
        return Pending || (!Entries.empty() && Entries[Cursor].Revision != SavedRevision);
    }

    void MarkSaved()
    {
        SavedRevision = Entries.empty() ? 0 : Entries[Cursor].Revision;
    }

    void Push(CMemoryWriter& Data, u32 Limit)
    {
        Pending = false;
        if (!Entries.empty())
        {
            auto& Previous = Entries[Cursor].Bytes;
            if (Previous.size() == Data.size() && (!Data.size() || !memcmp(Previous.data(), Data.pointer(), Data.size())))
                return;
        }

        while (Entries.size() > Cursor + 1)
        {
            Used -= Entries.back().Bytes.size();
            Entries.pop_back();
        }
        // Keep one current state even if the document itself exceeds the budget.
        while (!Entries.empty() && (Entries.size() > Limit || Used + Data.size() > 32u * 1024 * 1024))
        {
            Used -= Entries.front().Bytes.size();
            Entries.pop_front();
        }
        Entries.emplace_back();
        auto& State = Entries.back();
        State.Revision = NextRevision++;
        State.Bytes.resize(Data.size());
        if (Data.size())
            memcpy(State.Bytes.data(), Data.pointer(), Data.size());
        Used += Data.size();
        Cursor = Entries.size() - 1;
    }

    const xr_vector<u8>& CurrentBytes() const
    {
        VERIFY(!Entries.empty());
        return Entries[Cursor].Bytes;
    }

    u64 Revision() const
    {
        return Entries.empty() ? 0 : Entries[Cursor].Revision;
    }

    template <typename Reader>
    bool Seek(u64 RevisionId, Reader Restore)
    {
        if (Pending)
            return false;
        if (RevisionId == Revision())
            return true;
        for (size_t Index = 0; Index < Entries.size(); ++Index)
        {
            if (Entries[Index].Revision != RevisionId)
                continue;
            auto& Bytes = Entries[Index].Bytes;
            IReader Stream(Bytes.data(), int(Bytes.size()));
            if (!Restore(Stream))
                return false;
            Cursor = Index;
            return true;
        }
        return false;
    }

    bool CanStep(bool Forward) const
    {
        return Forward ? !Pending && Cursor + 1 < Entries.size() : Pending || Cursor > 0;
    }

    template <typename Reader>
    bool Step(bool Forward, Reader Restore)
    {
        if (Pending || !CanStep(Forward))
            return false;
        const size_t Target = Forward ? Cursor + 1 : Cursor - 1;
        auto& Bytes = Entries[Target].Bytes;
        IReader Stream(Bytes.data(), int(Bytes.size()));
        if (!Restore(Stream))
            return false;
        Cursor = Target;
        return true;
    }
};
