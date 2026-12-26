#pragma once

#ifndef _OP_TRIE_SERVANTS_TRIEOPTIONSIMPL__H_
#define _OP_TRIE_SERVANTS_TRIEOPTIONSIMPL__H_

#include <functional>
#include <filesystem>


#include <op/common/DependencyManager.h>
#include <op/common/ThreadPool.h>

#include <op/vtm/managers/BaseSegmentManager.h>

#include <op/trie/TrieOptions.h>
#include <op/trie/trie_error.h>

#include <op/trie/servants/TrieAllocatorImpl.h>
#include <op/trie/servants/LoggingImpl.h>
#include <op/trie/servants/TrieMemoryServiceImpl.h>
#include <op/trie/servants/SeviceUID.h>

namespace OP::trie::servants
{
    namespace opc = OP::common;

    /** concept of functor that evaluates Trie's node initial size depending on level */
    template <class F>
    concept eval_node_size_functor = std::invocable<F, vtm::dim_t> 
                                    && std::same_as<std::invoke_result_t<F, size_t>, vtm::dim_t>;

    class TrieResidenceServiceImpl
        : public TrieResidenceService
        , public opc::DependencyManager <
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


    class TrieOptionsImpl 
        : public TrieOptions
        , public EvalNodeSize
    {
        static vtm::dim_t eval_size(size_t level) noexcept
        {
            if(level == 0) return 256;
            if(level == 1) return 32;
            if(level == 2) return 8;
            return 4;
        }

    public:

        TrieOptionsImpl(std::filesystem::path path, OpenMode open_mode)
            : TrieOptionsImpl(&TrieOptionsImpl::eval_size, std::move(path), open_mode)
        {
        }

        template <eval_node_size_functor FEvalNodeSize>
        TrieOptionsImpl(
            FEvalNodeSize&& eval_node_size,
            const std::filesystem::path& path,
            OpenMode open_mode
            )
            : _eval_node_size(std::forward<FEvalNodeSize>(eval_node_size))
            , _open_mode(open_mode)
        {
            std::unique_ptr<vtm::SegmentManager> segment_manager = ( open_mode == OpenMode::create )
                ? vtm::BaseSegmentManager::create_new(
                    path,
                    vtm::SegmentOptions().segment_size(0x110000))
                : vtm::BaseSegmentManager::open(path);

            auto& dep_graph = _registry.resolve_dependencies(
                std::make_unique<TrieMemoryServiceImpl>(),
                std::make_unique<TrieAllocatorServiceImpl>(), //plays both roles: TrieMemoryService, TrieTransactionService
                std::move(segment_manager),
                std::ref(_logging),
                _open_mode,
                TrieResidenceServiceImpl{},
                std::ref(*this), //plays both roles: TrieOptions, TrieResidenceService
                //std::ref(_thread_pool)
                std::make_unique<OP::utils::ThreadPool>()
            );
            _allocator_service = &dep_graph.get<TrieAllocatorService>();
            _memory_service = &dep_graph.get<TrieMemoryService>();
            _transaction_service = &dep_graph.get<TrieTransactionService>();
            _residence_service = &dep_graph.get<TrieResidenceService>();
        }

        [[nodiscard]] virtual const EvalNodeSize& init_node_size() const noexcept override
        {
            return *this;
        }

        [[nodiscard]] virtual TrieResidenceService& residence_service() noexcept override
        {
            return *_residence_service;    
        }
        
        [[nodiscard]] virtual TrieAllocatorService& allocator_service() noexcept override
        {
            return *_allocator_service;
        }

        [[nodiscard]] virtual TrieMemoryService& memory_service() noexcept override
        {
            return *_memory_service;    
        }

        [[nodiscard]] virtual TrieTransactionService& transaction_service() noexcept override
        {
            return *_transaction_service;
        }

        [[nodiscard]] virtual Logging& logging() noexcept override
        {
            return _logging;
        }


    private:

        //
        // EvalNodeSize
        //
        virtual vtm::dim_t init_node_size(size_t level) const noexcept override
        {
            return _eval_node_size(level);
        }

    private:
        std::function<vtm::dim_t(size_t)> _eval_node_size;
        OP::common::ServiceRegistry _registry;
        //OP::utils::ThreadPool _thread_pool; 
        OpenMode _open_mode;
        LoggingImpl _logging{};
        vtm::FarAddress* _service_addresses;
        TrieAllocatorService* _allocator_service = nullptr;
        TrieMemoryService* _memory_service = nullptr;
        TrieTransactionService* _transaction_service = nullptr;
        TrieResidenceService* _residence_service = nullptr;
    };

    
    struct DefaultEvalNodeSize : EvalNodeSize
    {
        virtual vtm::dim_t init_node_size(size_t level) const noexcept override
        {
            switch (level)
            {
            case 0: return 256;
            case 1: return 32;
            case 2: return 8;
            default:
                return 4;
            }
        }
    };

    namespace details::factories
    {
        inline auto make_default_logging() noexcept
        {
            return servants::LoggingImpl{};
        }

        inline TrieResidenceServiceImpl make_residence_service() noexcept
        {
            return TrieResidenceServiceImpl{};
        }

        inline DefaultEvalNodeSize make_node_size_estimation() noexcept
        {
            return DefaultEvalNodeSize{};
        }
    }//ns:details::factories

    struct TrieOptionsCustomizable
        : public TrieOptions
        , public opc::DependencyManager<
            opc::expecting<OP::vtm::SegmentManager>(),
            opc::expecting<OP::utils::ThreadPool>(),
            opc::expecting<OpenMode>(),
            opc::expecting<EvalNodeSize>(),
            opc::expecting<TrieResidenceService>(),
            opc::expecting<TrieAllocatorService>(),
            opc::expecting<TrieMemoryService>(),
            opc::expecting<TrieTransactionService>(),
            opc::expecting<Logging>()
            ,opc::or_default_factory(&details::factories::make_residence_service)
            ,opc::or_default_value(DefaultEvalNodeSize{})
            //, opc::or_default_factory(&details::factories::make_node_size_estimation)
            //,opc::or_default_value(TrieResidenceServiceImpl{})
            //opc::or_default_factory(&details::factories::make_default_logging)
            >
    {
            [[nodiscard]] virtual const EvalNodeSize& init_node_size() const noexcept override
            {
                return resolve<EvalNodeSize>();
            }

            [[nodiscard]] virtual TrieResidenceService& residence_service() noexcept override
            {
                return resolve<TrieResidenceService>();
            }

            [[nodiscard]] virtual TrieAllocatorService& allocator_service() noexcept override
            {
                return resolve<TrieAllocatorService>();
            }

            [[nodiscard]] virtual TrieMemoryService& memory_service() noexcept override
            {
                return resolve<TrieMemoryService>();
            }

            [[nodiscard]] virtual TrieTransactionService& transaction_service() noexcept override
            {
                return resolve<TrieTransactionService>();
            }

            [[nodiscard]] virtual Logging& logging() noexcept override
            {
                return resolve<Logging>();
            }

    protected:
        virtual void on_complete() override 
        {
            //auto open_mode = resolve<OpenMode>();
            //auto& thread_pool = resolve<OP::utils::ThreadPool>();
            //auto& residence_manager = resolve<TrieResidenceService>();
            //auto& segment_manager = resolve<vtm::SegmentManager>();
            //if (open_mode == OpenMode::create)
            //{
            //    auto user_space = residence_manager.residence(ServiceUID::user_space);
            //    // allocate memory pool service
            //    std::ignore = std::make_unique<vtm::AppendOnlyMemoryPool>(*user_space, true);
            //}
            //else
            //{
                //segment_manager = vtm::BaseSegmentManager::open(path);
                //auto [start_addr, space_size] = segment_manager->user_space(0);
                //auto ro_tbl = segment_manager->readonly_block(start_addr, addr_table_size_c);
                //_service_addresses = reinterpret_cast<vtm::FarAddress*>(ro_tbl.pos());
                //append_pool =
                //    std::make_unique<vtm::AppendOnlyMemoryPool>(_service_addresses[ServiceUID::space_pool_service]);
            //}
        }
    };
}//ns: OP::trie::servants

#endif //_OP_TRIE_SERVANTS_TRIEOPTIONSIMPL__H_
