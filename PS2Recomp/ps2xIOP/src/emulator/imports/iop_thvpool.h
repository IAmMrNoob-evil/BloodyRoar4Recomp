#pragma once

#include <cstdint>
#include <map>

namespace ps2x::iop::detail
{
    struct IopCpuState;
    class IopMemory;

    // Variable-length memory pools (thvpool).
    class IopThvpool
    {
    public:
        explicit IopThvpool(IopMemory &memory) noexcept;

        void reset();
        [[nodiscard]] bool dispatchImport(uint16_t ordinal, IopCpuState &cpu);

    private:
        struct Pool
        {
            uint32_t attr = 0;
            uint32_t option = 0;
            uint32_t base = 0;
            uint32_t size = 0;
            std::map<uint32_t, uint32_t> blocks; // address -> size, including the block header
        };

        [[nodiscard]] static uint32_t freeSize(const Pool &pool);
        [[nodiscard]] static int32_t allocate(Pool &pool, uint32_t size);

        IopMemory &m_memory;
        std::map<int32_t, Pool> m_pools;
        int32_t m_nextId = 1;
    };
}
