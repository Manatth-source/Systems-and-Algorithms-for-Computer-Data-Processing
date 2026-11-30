#pragma once
#include <functional>
#include <utility>
#include <vector>
#include <string>


namespace structure
{
	template <class Key, class Value>
	struct ListNode {
		Key key;
		Value value;
		ListNode* next;

		ListNode(Key k, Value v, ListNode* n) : key(std::move(k)), value(std::move(v)), next(n) {}
	};


    template <class Key, class Value, class Eq>
    class SinglyLinkedList {
    public:
        using Node = ListNode<Key, Value>;

        explicit SinglyLinkedList(Eq eq = Eq()) : eq_(std::move(eq)) {}
        ~SinglyLinkedList() { clear(); }


        SinglyLinkedList(const SinglyLinkedList&) = delete;
        SinglyLinkedList& operator=(const SinglyLinkedList&) = delete;


        Node* find(const K& key) const {
            for (Node* n = head_; n != nullptr; n = n->next)
                if (eq_(n->key, key)) return n;
            return nullptr;
        }


        void push_front(Key key, Value value) {
            head_ = new Node(std::move(key), std::move(value), head_);
            ++size_;
        }


        std::size_t size() const { return size_; }


        void clear() {
            while (head_ != nullptr) {
                Node* n = head_;
                head_ = n->next;
                delete n;
            }
            size_ = 0;
        }

    private:
        Eq eq_;
        Node* head_ = nullptr;
        std::size_t size_ = 0;
    };


    template <class Key, class Value, class Hash, class Eq>
	class HashTable
	{
	public:
        using List = SinglyLinkedList<Key, Value, Eq>;
        using Node = List::Node;
        using Logger = std::function<void(const std::string&)>;

        static constexpr std::size_t kDefaultCapacity = 8;
        static constexpr double kDefaultMaxLoad = 0.75;
        static constexpr std::size_t kDefaultGrowth = 2;

        explicit HashTable(Hash hash = Hash(), Eq eq = Eq(),
            std::size_t capacity = kDefaultCapacity,
            double max_load_factor = kDefaultMaxLoad,
            std::size_t growth_factor = kDefaultGrowth,
            Logger log = nullptr)
            : hash_(std::move(hash)),
            eq_(std::move(eq)),
            max_load_(max_load_factor),
            growth_(growth_factor),
            log_(std::move(log)),
            capacity_(capacity) {
            if (capacity < 1) throw std::invalid_argument("capacity must be >= 1");
            if (max_load_factor <= 0) throw std::invalid_argument("max_load_factor must be > 0");
            if (growth_factor < 2) throw std::invalid_argument("growth_factor must be >= 2");
            buckets_ = make_buckets(capacity_);
        }
	private:
	};
}