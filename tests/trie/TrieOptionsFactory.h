#pragma once
#ifndef _TEST_TRIE_OPTIONS_FACTORY__H_
#define _TEST_TRIE_OPTIONS_FACTORY__H_

#include <memory>

#include <op/common/ThreadPool.h>
#include <op/common/DependencyManager.h>

#include <op/vtm/managers/EventSourcingSegmentManager.h>
#include <op/vtm/managers/BaseSegmentManager.h>
#include <op/vtm/managers/InMemMemoryChangeHistory.h>

#include <op/trie/servants/TrieOptionsImpl.h>


namespace test::trie
{
    class TrieFactoryBase
    {
    public:
        [[nodiscard]] virtual std::shared_ptr<OP::trie::TrieOptions> create(
            const char* test_file_name,
            OP::trie::OpenMode mode) = 0;
    };

    class NoTranTrieFactory : public TrieFactoryBase
    {
    public:
        [[nodiscard]] std::shared_ptr<OP::trie::TrieOptions> create(
            const char* test_file_name,
            OP::trie::OpenMode mode) override
        {
            using namespace OP::vtm;
            using namespace OP::trie;
            using namespace OP::trie::servants;

            auto
                base_segment_manager = mode == OpenMode::create
                ? BaseSegmentManager::create_new(test_file_name, SegmentOptions().segment_size(0x110000))
                : BaseSegmentManager::open(test_file_name);

            std::shared_ptr<TrieOptionsCustomizable> options_impl{ new TrieOptionsCustomizable{} };

            auto& dep_graph = _service_registry.resolve_dependencies(
                std::ref(_threads),
                std::move(base_segment_manager),
                mode,
                DefaultEvalNodeSize{},
                TrieResidenceServiceImpl{},
                std::make_unique<TrieAllocatorServiceImpl>(),
                TrieMemoryServiceImpl{},
                LoggingImpl{},
                options_impl //shared_ptr<TrieOptions>
            );
            assert(&dep_graph.get<TrieOptions>());
            return options_impl;
        }
    private:
        OP::common::ServiceRegistry _service_registry{};
        OP::utils::ThreadPool _threads{};
    };

    class WithTranTrieFactory : public TrieFactoryBase
    {
    public:
        [[nodiscard]] std::shared_ptr<OP::trie::TrieOptions> create(
            const char* test_file_name,
            OP::trie::OpenMode mode) override
        {
            using namespace OP::vtm;
            using namespace OP::trie;
            using namespace OP::trie::servants;

            return std::shared_ptr<TrieOptions> {new TrieOptionsImpl(test_file_name, mode)};
        }
    };


}//ns:test::trie
#endif //_TEST_TRIE_OPTIONS_FACTORY__H_