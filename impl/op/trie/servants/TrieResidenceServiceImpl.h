#pragma once
#ifndef _OP_TRIE_SERVANTS_TRIERESIDENCESERVICEIMPL__H_
#define _OP_TRIE_SERVANTS_TRIERESIDENCESERVICEIMPL__H_

#include <op/common/DependencyManager.h>

#include <op/vtm/SegmentManager.h>

#include <op/trie/TrieOptions.h>

namespace OP::trie::servants
{

    /**
    *   \brief Default implementation of TrieResidenceService.
    *   Class implemented  on top of DependencyManager, that suppose expected
    *   dependency resolved automatically by class owner
    */
    class TrieResidenceServiceImpl
        : public TrieResidenceService
        , public opc::DependencyManager<
            opc::expecting<OpenMode>(),
            opc::expecting<OP::vtm::SegmentManager>()
        >
    {

        [[nodiscard]] virtual trie_version_t version() const override
        {
            vtm::SegmentManager& segment_manager = resolve<vtm::SegmentManager>();
            auto addr = std::atomic_ref<vtm::FarAddress>(_services_array[ServiceUID::trie_header]).load();
            auto trie_header = vtm::view<TrieHeader>(segment_manager, addr);
            return std::atomic_ref(trie_header->_version).load();
        }

        [[nodiscard]] virtual residence_t residence(unsigned service_id) const noexcept override
        {
            if (service_id < ServiceUID::_last_)
                return residence_t{
                std::atomic_ref<vtm::FarAddress>(_services_array[service_id]).load() };
            return residence_t{
                OP::Exception{ OP::trie::ErrorCodes::er_no_service_residence, service_id }
            };
        }

        [[nodiscard]] virtual std::uint64_t nodes_allocated() const override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            auto addr = std::atomic_ref<vtm::FarAddress>(_services_array[ServiceUID::trie_header]).load();
            auto trie_header = vtm::view<TrieHeader>(segment_manager, addr);
            return std::atomic_ref(trie_header->_nodes_allocated).load();
        }

        virtual void store_residence(vtm::FarAddress address, unsigned uid) override
        {
            if (uid < ServiceUID::_last_)
                std::atomic_ref<vtm::FarAddress>(_services_array[uid]).store(address);
            else
                throw std::invalid_argument("Invalid service ID, use indexes defined in ServiceUID");
        }

        [[nodiscard]] virtual std::uint64_t count() const override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            auto addr = std::atomic_ref<vtm::FarAddress>(_services_array[ServiceUID::trie_header]).load();
            auto trie_header = vtm::view<TrieHeader>(segment_manager, addr);
            return std::atomic_ref(trie_header->_count).load();
        }

    protected:
        virtual void on_complete() override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            const auto open_mode = resolve<OpenMode>();

            if (open_mode == OpenMode::create)
            {
                auto [start_addr, space_size] = segment_manager.user_space(0);
                segment_manager.ensure_segment(segment_manager.segment_of(start_addr));
                // allocate navigation table
                auto wr_tbl = vtm::array_accessor<vtm::FarAddress>(
                    segment_manager, start_addr, ServiceUID::_last_);
                _services_array = static_cast<vtm::FarAddress*>(wr_tbl);
                for (auto& nil_addr : wr_tbl) //init all address with nil
                    nil_addr = {};
                start_addr += addr_table_size_c;
                // store trie header
                _services_array[ServiceUID::trie_header] = start_addr;
                start_addr += OP::utils::align_on(
                    OP::utils::memory_requirement<TrieHeader>::element_size_c, vtm::SegmentDef::align_c);
                _services_array[ServiceUID::user_space] = start_addr;
                std::ignore = segment_manager
                    .accessor<TrieHeader>(_services_array[ServiceUID::trie_header])
                    .make_new();
            }
            else
            {
                auto [start_addr, space_size] = segment_manager.user_space(0);
                auto wr_tbl = vtm::array_accessor<vtm::FarAddress>(
                    segment_manager, start_addr, ServiceUID::_last_);
                _services_array = static_cast<vtm::FarAddress*>(wr_tbl);
            }
        }

    private:
        constexpr static inline vtm::segment_pos_t addr_table_size_c =
            OP::utils::align_on(
                OP::utils::memory_requirement<vtm::FarAddress>::array_size(static_cast<unsigned>(ServiceUID::_last_)),
                vtm::SegmentDef::align_c
            );


        virtual TrieResidenceService& increase_version() override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            auto header = segment_manager
                .accessor<TrieHeader>(
                    _services_array[ServiceUID::trie_header]);

            std::atomic_ref(header->_version).fetch_add(1);
            return *this;
        }

        virtual TrieResidenceService& increase_count(std::int64_t amount = 1) override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            auto header = segment_manager
                .accessor<TrieHeader>(
                    _services_array[ServiceUID::trie_header]);

            std::atomic_ref(header->_count).fetch_add(amount);
            return *this;
        }

        virtual void increase_nodes_allocated(std::int64_t amount = 1) override
        {
            auto& segment_manager = resolve<vtm::SegmentManager>();
            auto header = segment_manager
                .accessor<TrieHeader>(
                    _services_array[ServiceUID::trie_header]);

            std::atomic_ref(header->_nodes_allocated).fetch_add(amount);
        }

        [[nodiscard]] virtual vtm::FarAddress root() const override
        {
            return *residence(ServiceUID::trie_root);
        }

        virtual void set_root(vtm::FarAddress root_addr) override
        {
            store_residence(root_addr, ServiceUID::trie_root);
        }


    private:
        vtm::FarAddress* _services_array = nullptr;
    };


}//ns:OP::trie::servants
#endif //_OP_TRIE_SERVANTS_TRIERESIDENCESERVICEIMPL__H_