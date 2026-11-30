#pragma once
#include <functional>
#include <utility>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstddef>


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
    class SinglyLinkedList 
    {
    public:
        using Node = ListNode<Key, Value>;

        explicit SinglyLinkedList(Eq eq = Eq()) : eq_(std::move(eq)) 
        {}
        ~SinglyLinkedList() { clear(); }


        SinglyLinkedList(SinglyLinkedList&& other)
            : eq_(std::move(other.eq_))
            , head_(other.head_)
            , size_(other.size_)
        {
            other.head_ = nullptr;
            other.size_ = 0;
        }


        SinglyLinkedList& operator=(SinglyLinkedList&& other)
        {
            if (this != &other) {
                clear();
                eq_ = std::move(other.eq_);
                head_ = other.head_;
                size_ = other.size_;
                other.head_ = nullptr;
                other.size_ = 0;
            }
            return *this;
        }


        SinglyLinkedList(const SinglyLinkedList&) = delete;
        SinglyLinkedList& operator=(const SinglyLinkedList&) = delete;


        Node* find(const Key& key) const 
        {
            for (Node* n = head_; n != nullptr; n = n->next)
                if (eq_(n->key, key)) return n;
            return nullptr;
        }


        void push_front(Key key, Value value) 
        {
            head_ = new Node(std::move(key), std::move(value), head_);
            ++size_;
        }


        std::size_t size() const { return size_; }


        void push_front_node(Node* n) 
        {
            n->next = head_;
            head_ = n;
            ++size_;
        }


        Node* pop_front() 
        {
            Node* n = head_;
            if (n != nullptr) {
                head_ = n->next;
                n->next = nullptr;
                --size_;
            }
            return n;
        }


        void clear() 
        {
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
        using Node = typename List::Node;
        using Logger = std::function<void(const std::string&)>;

        static constexpr std::size_t kDefaultCapacity = 8;
        static constexpr double kDefaultMaxLoad = 0.75;
        static constexpr std::size_t kDefaultGrowth = 2;


        explicit HashTable(Hash hash = Hash(), Eq eq = Eq(),
            std::size_t capacity = kDefaultCapacity,
            double max_load_factor = kDefaultMaxLoad,
            std::size_t growth_factor = kDefaultGrowth,
            Logger log = nullptr)
            : hash_(std::move(hash))
            , eq_(std::move(eq))
            , max_load_(max_load_factor)
            , growth_(growth_factor)
            , log_(std::move(log))
            , capacity_(capacity) 
        {
            if (capacity < 1) throw std::invalid_argument("capacity must be >= 1");
            if (max_load_factor <= 0) throw std::invalid_argument("max_load_factor must be > 0");
            if (growth_factor < 2) throw std::invalid_argument("growth_factor must be >= 2");
            buckets_ = make_buckets(capacity_);
            if (log_)
                log_("[ctor] capacity=" + std::to_string(capacity_) +
                    ", max_load=" + std::to_string(max_load_) +
                    ", growth=" + std::to_string(growth_));
        }


        bool put(Key key, Value value) 
        {
            {
                Node* n = bucket(key).find(key);
                if (n != nullptr) {
                    n->value = std::move(value);
                    if (log_) log_("[put] ключ существует: значение заменено");
                    return false;
                }
            }

            if (static_cast<double>(size_ + 1) > static_cast<double>(capacity_) * max_load_)
                resize(capacity_ * growth_);

            List& b = bucket(key);
            b.push_front(std::move(key), std::move(value));
            ++size_;
            if (log_) log_("[put] новый ключ добавлен, size=" + std::to_string(size_));
            return true;
        }


        const Value* get(const Key& key) const 
        {
            const Node* n = bucket(key).find(key);
            if (log_) log_(n == nullptr ? "[get] ключ не найден" : "[get] ключ найден");
            return n == nullptr ? nullptr : &n->value;
        }


        bool contains(const Key& key) const 
        { 
            const bool found = bucket(key).find(key) != nullptr;
            if (log_) log_(found ? "[contains] true" : "[contains] false");
            return found;
        }


        std::size_t size() const
        {
            if (log_) log_("[size] " + std::to_string(size_));
            return size_;
        }

        std::size_t capacity() const
        {
            if (log_) log_("[capacity] " + std::to_string(capacity_));
            return capacity_;
        }

        double load_factor() const
        {
            const double lf = static_cast<double>(size_) / capacity_;
            if (log_) log_("[load_factor] " + std::to_string(lf));
            return lf;
        }


        std::size_t max_chain_length() const
        {
            std::size_t best = 0;
            for (const List& b : buckets_) best = b.size() > best ? b.size() : best;
            if (log_) log_("[max_chain_length] " + std::to_string(best));
            return best;
        }


    private:
        std::vector<List> make_buckets(std::size_t n) const 
        {
            std::vector<List> v;
            v.reserve(n);
            for (std::size_t i = 0; i < n; ++i) v.emplace_back(eq_);
            return v;
        }


        List& bucket(const Key& key) { return buckets_[hash_(key) % capacity_]; }
        const List& bucket(const Key& key) const { return buckets_[hash_(key) % capacity_]; }


        void resize(std::size_t new_capacity) 
        {
            std::vector<List> nb = make_buckets(new_capacity);

            for (List& b : buckets_)
                while (Node* n = b.pop_front()) 
                    nb[hash_(n->key) % new_capacity].push_front_node(n);

            std::size_t old_capacity = capacity_;
            buckets_ = std::move(nb);
            capacity_ = new_capacity;
            if (log_)
                log_("[table] расширение: ёмкость " + std::to_string(old_capacity) + " -> " +
                    std::to_string(new_capacity) + ", записей " + std::to_string(size_));
        }

        Hash hash_;
        Eq eq_;
        double max_load_;
        std::size_t growth_;
        Logger log_;
        std::size_t capacity_;
        std::size_t size_ = 0;
        std::vector<List> buckets_;
    };
}