#include "iop_thvpool.h"

#include "../core/iop_cpu.h"
#include "../core/iop_memory.h"

namespace ps2x::iop::detail
{
    namespace
    {
        constexpr uint32_t kBlockHeader = 8u;
        constexpr int32_t kNoMemory = -400;
        constexpr int32_t kUnknownPool = -411;
        constexpr int32_t kIllegalBlock = -426;
        constexpr int32_t kIllegalSize = -427;
    }

    IopThvpool::IopThvpool(IopMemory &memory) noexcept
        : m_memory(memory)
    {
    }

    void IopThvpool::reset()
    {
        m_pools.clear();
        m_nextId = 1;
    }

    uint32_t IopThvpool::freeSize(const Pool &pool)
    {
        uint32_t used = 0u;
        for (const auto &[address, size] : pool.blocks)
            used += size;
        return pool.size - used;
    }

    int32_t IopThvpool::allocate(Pool &pool, uint32_t size)
    {
        if (size == 0u || size > pool.size)
            return kIllegalSize;
        const uint32_t needed = ((size + 7u) & ~7u) + kBlockHeader;
        uint32_t cursor = pool.base;
        for (const auto &[address, blockSize] : pool.blocks)
        {
            if (address - cursor >= needed)
                break;
            cursor = address + blockSize;
        }
        if (pool.base + pool.size - cursor < needed)
            return kNoMemory;
        pool.blocks.emplace(cursor, needed);
        return static_cast<int32_t>(cursor + kBlockHeader);
    }

    bool IopThvpool::dispatchImport(uint16_t ordinal, IopCpuState &cpu)
    {
        const auto setV0 = [&](int32_t value)
        {
            cpu.gpr[2] = static_cast<uint32_t>(value);
        };

        if (ordinal == 4u) // CreateVpl({attr, option, size})
        {
            Pool pool;
            pool.attr = m_memory.read32(cpu.gpr[4]);
            pool.option = m_memory.read32(cpu.gpr[4] + 4u);
            pool.size = m_memory.read32(cpu.gpr[4] + 8u) & ~7u;
            if (pool.size == 0u)
            {
                setV0(kIllegalSize);
                return true;
            }
            pool.base = m_memory.allocate(pool.size, 16u);
            if (pool.base == 0u)
            {
                setV0(kNoMemory);
                return true;
            }
            const int32_t id = m_nextId++;
            m_pools.emplace(id, std::move(pool));
            setV0(id);
            return true;
        }
        if (ordinal < 4u || ordinal > 12u || ordinal == 10u)
            return false;

        const auto it = m_pools.find(static_cast<int32_t>(cpu.gpr[4]));
        if (it == m_pools.end())
        {
            setV0(kUnknownPool);
            return true;
        }
        Pool &pool = it->second;
        const uint32_t a1 = cpu.gpr[5];
        switch (ordinal)
        {
        case 5: // DeleteVpl
            (void)m_memory.freeAllocation(pool.base);
            m_pools.erase(it);
            setV0(0);
            break;
        case 6: // AllocateVpl; TODO should block while the pool is full instead of failing
        case 7: // pAllocateVpl
        case 8: // ipAllocateVpl
            setV0(allocate(pool, a1));
            break;
        case 9: // FreeVpl
            setV0(a1 >= kBlockHeader && pool.blocks.erase(a1 - kBlockHeader) != 0u ? 0 : kIllegalBlock);
            break;
        default: // ReferVplStatus / iReferVplStatus
            m_memory.write32(a1 + 0u, pool.attr);
            m_memory.write32(a1 + 4u, pool.option);
            m_memory.write32(a1 + 8u, pool.size);
            m_memory.write32(a1 + 12u, freeSize(pool));
            m_memory.write32(a1 + 16u, 0u); // waiting threads
            setV0(0);
            break;
        }
        return true;
    }
}
