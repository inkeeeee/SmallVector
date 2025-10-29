#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <variant>
#include <memory>
#include <iterator>

namespace smv {

struct default_init_t {};

namespace dtl {
    template <typename T, std::size_t N, typename Allocator = std::allocator<T>>
    requires (N > 0)
    class small_vector_base {
    protected:
        template<typename U, std::size_t M, typename Alloc>
        friend class small_vector;
        
        using alloc_traits = std::allocator_traits<Allocator>;
        std::size_t size_ = 0;

        struct stack_storage {
            alignas(T) std::byte buf[N * sizeof(T)];
            
            T* data() noexcept { return reinterpret_cast<T*>(buf); }
            const T* data() const noexcept { return reinterpret_cast<const T*>(buf); }
            
        }; 

        struct heap_storage {
            T* data_ = nullptr;
            std::size_t capacity_ = 0;
            
            T* data() noexcept { return data_; }
            const T* data() const noexcept { return data_; }
        };

        using storage_type = std::variant<heap_storage, stack_storage>;
        
        storage_type storage_ = stack_storage{};
        Allocator alloc_ = Allocator();

    public:
        
        T* data() noexcept {
            return std::visit([](auto& s) { return s.data(); }, storage_);
        }
        
        const T* data() const noexcept {
            return std::visit([](const auto& s) { return s.data(); }, storage_);
        }
        
        std::size_t capacity() const {
            if (using_stack_storage()) return N;
            return std::get<heap_storage>(storage_).capacity_;
        }

        std::size_t size() const { return size_; }
     
        bool using_stack_storage() const noexcept {
            return std::holds_alternative<stack_storage>(storage_);
        }
        
        bool using_heap_storage() const noexcept {
            return std::holds_alternative<heap_storage>(storage_);
        }
        
        void destroy_elements() noexcept {
            for (std::size_t i = 0; i < size_; ++i)
                alloc_traits::destroy(alloc_, data() + i);
            size_ = 0;
        }
        


        void deallocate() noexcept {
            destroy_elements();
            if (using_stack_storage()) return;

            if (!data()) return;

            alloc_traits::deallocate(alloc_, data(), capacity());
            std::get<heap_storage>(storage_).data_ = nullptr;
            std::get<heap_storage>(storage_).capacity_ =  0;
        }

        void reallocate(std::size_t new_capacity) {
            heap_storage new_storage;
            new_storage.data_ = alloc_traits::allocate(alloc_, new_capacity);
            new_storage.capacity_ = new_capacity;

            std::size_t i = 0;
            try {
                for (;i < size_; ++i)
                    alloc_traits::construct(alloc_, new_storage.data_ + i, std::move_if_noexcept(data()[i]));
            } catch(...) {
                for (std::size_t j = 0; j < i; ++j) 
                    alloc_traits::destroy(alloc_, new_storage.data_ + j);
                alloc_traits::deallocate(alloc_, new_storage.data_, new_capacity);
                throw;
            }

            for (std::size_t j = 0; j < size_; ++j) 
                alloc_traits::destroy(alloc_, data() + j);
            if (using_heap_storage()) alloc_traits::deallocate(alloc_, data(), capacity());
            
            storage_ = new_storage;
        }

        void set_stack_storage() noexcept { storage_ = stack_storage{}; }
        void set_heap_storage() noexcept { storage_ = heap_storage{}; }


        ~small_vector_base() {
            deallocate();
        }

        explicit small_vector_base(std::size_t capacity, const Allocator& alloc = Allocator()) : alloc_(alloc) {
            if (capacity > max_size()) throw std::length_error("");

            if (capacity <= N) {
                storage_ = stack_storage{};
                return;
            } else {
                heap_storage storage;
                storage.data_ = alloc_traits::allocate(alloc_, capacity);
                storage.capacity_ = capacity;
                storage_ = storage;
            }
        }

        explicit small_vector_base(std::size_t capacity, Allocator&& alloc) : alloc_(std::move(alloc)) {
            if (capacity > max_size()) throw std::length_error("");

            if (capacity <= N) {
                storage_ = stack_storage{};
                return;
            } else {
                heap_storage storage;
                storage.data_ = alloc_traits::allocate(alloc_, capacity);
                storage.capacity_ = capacity;
                storage_ = storage;
            }
        }



        small_vector_base() noexcept(std::is_nothrow_default_constructible<Allocator>::value) = default;
        small_vector_base(const small_vector_base&) = delete;
        small_vector_base(small_vector_base&&) = delete;
        small_vector_base &operator=(const small_vector_base&) = delete;
        small_vector_base &operator=(small_vector_base&&) = delete;

        void swap(small_vector_base &rhs) noexcept(alloc_traits::propagate_on_container_swap::value || alloc_traits::is_always_equal::value) {
            if constexpr (alloc_traits::propagate_on_container_swap::value)
                std::swap(alloc_, rhs.alloc_);

            else if constexpr (!alloc_traits::is_always_equal::value) 
                if (alloc_ != rhs.alloc_) throw std::logic_error("poplach");
            
            std::swap(storage_, rhs.storage_);
            std::swap(size_, rhs.size_);
        }
        
        std::size_t max_size() const noexcept { return alloc_traits::max_size(alloc_); }
    };
}
/**
 * @file small_vector.hpp
 * @brief Small vector implementation with stack-allocated storage for small sizes
 */

/**
 * @brief A vector-like container with small buffer optimization
 * 
 * @tparam T The type of elements stored in the vector
 * @tparam N The number of elements that can be stored in the stack buffer
 * @tparam Allocator The allocator to use for heap allocations
 * 
 * This container stores small arrays (up to N elements) on the stack to avoid
 * heap allocations. For larger arrays, it dynamically allocates memory on the heap.
 */
template <typename T, std::size_t N, typename Allocator = std::allocator<T>>
class small_vector final : private dtl::small_vector_base<T, N, Allocator> {
    using base = dtl::small_vector_base<T, N, Allocator>;
    using base::size_;
    using base::storage_;
    using base::alloc_;
    using alloc_traits = base::alloc_traits;
    using base::destroy_elements;
    using base::deallocate;
    using base::set_stack_storage;
    using base::set_heap_storage;

public:
    using value_type = T;                        ///< The type of elements stored in the vector
    using size_type = std::size_t;               ///< The type used for size operations
    using reference = T&;                        ///< Reference to element type
    using const_reference = const T&;            ///< Const reference to element type
    using pointer = T*;                          ///< Pointer to element type
    using const_pointer = const T*;              ///< Const pointer to element type
    using iterator = T*;                         ///< Iterator type (random access)
    using const_iterator = const T*;             ///< Const iterator type
    using reverse_iterator = std::reverse_iterator<iterator>;          ///< Reverse iterator type
    using const_reverse_iterator = std::reverse_iterator<const_iterator>; ///< Const reverse iterator type
   
    using base::swap;
    using base::using_heap_storage;
    using base::using_stack_storage;

    /**
     * @brief Default constructor
     * 
     * Constructs an empty small_vector with default-constructed allocator
     */
    small_vector() noexcept(std::is_nothrow_default_constructible<Allocator>::value) = default;
    
    /**
     * @brief Construct with allocator
     * 
     * @param alloc The allocator to use
     */
    explicit small_vector(const Allocator& alloc) : base(0, alloc) {}
    
    /**
     * @brief Construct with count default-initialized elements
     * 
     * @param count Number of elements to create
     */
    explicit small_vector(size_type count) : small_vector(count, Allocator()) {}
    
    /**
     * @brief Construct with count default-initialized elements and allocator
     * 
     * @param count Number of elements to create
     * @param alloc The allocator to use
     */
    small_vector(size_type count, const Allocator& alloc) : base(count, alloc) {
        fill(count, T{});
    }
    
    /**
     * @brief Construct with count default-initialized elements (uninitialized storage)
     * 
     * @param count Number of elements to create
     * @param dit Default initialization tag
     */
    small_vector(size_type count, default_init_t dit) : small_vector(count, dit, Allocator()) {}
    
    /**
     * @brief Construct with count default-initialized elements and allocator
     * 
     * @param count Number of elements to create
     * @param dit Default initialization tag
     * @param alloc The allocator to use
     */
    small_vector(size_type count, default_init_t, const Allocator& alloc) : base(count, alloc) {
        default_fill(count);
    }

    /**
     * @brief Construct with count copies of value
     * 
     * @param count Number of elements to create
     * @param value Value to copy into each element
     * @param alloc The allocator to use
     */
    small_vector(size_type count, const value_type &value, const Allocator& alloc) : base(count, alloc) {
        fill(count, value);
    }

    /**
     * @brief Construct with count copies of value
     * 
     * @param count Number of elements to create
     * @param value Value to copy into each element
     */
    small_vector(size_type count, const value_type &value) : small_vector(count, value, Allocator()) {}
    
    /**
     * @brief Construct from forward iterator range
     * 
     * @tparam FwdIt Forward iterator type
     * @param first Beginning of range
     * @param last End of range
     * @param alloc The allocator to use
     */
    template<std::forward_iterator FwdIt>
    small_vector(FwdIt first, FwdIt last, const Allocator &alloc) : base(static_cast<size_type>(std::distance(first, last)), alloc) {
        for (; first != last; ++first) {
            alloc_traits::construct(alloc_, data() + size_, *first);
            ++size_;
        }
    }

    /**
     * @brief Construct from forward iterator range
     * 
     * @tparam FwdIt Forward iterator type
     * @param first Beginning of range
     * @param last End of range
     */
    template<std::forward_iterator FwdIt>
    small_vector(FwdIt first, FwdIt last) : small_vector(first, last, Allocator()) {}
    
    /**
     * @brief Construct from input iterator range
     * 
     * @tparam InIt Input iterator type
     * @param first Beginning of range
     * @param last End of range
     * @param alloc The allocator to use
     */
    template<std::input_iterator InIt>
    requires (!std::forward_iterator<InIt>)
    small_vector(InIt first, InIt last, const Allocator &alloc) : small_vector(alloc) {
        std::copy(first, last, std::back_inserter(*this));
    }

    /**
     * @brief Construct from input iterator range
     * 
     * @tparam InIt Input iterator type
     * @param first Beginning of range
     * @param last End of range
     */
    template<std::input_iterator InIt>
    requires (!std::forward_iterator<InIt>)
    small_vector(InIt first, InIt last) : small_vector(first, last, Allocator()) {}
    
    /**
     * @brief Construct from initializer list
     * 
     * @param init Initializer list
     */
    small_vector(std::initializer_list<T> init) : small_vector(init.begin(), init.end()) {}
    
    /**
     * @brief Construct from initializer list with allocator
     * 
     * @param init Initializer list
     * @param alloc The allocator to use
     */
    small_vector(std::initializer_list<T> init, const Allocator& alloc) : small_vector(init.begin(), init.end(), alloc) {}
    
    /**
     * @brief Copy construct from small_vector with different stack size
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to copy from
     * @param alloc The allocator to use
     */
    template <size_type I>
    small_vector(const small_vector<T, I, Allocator>& other, const Allocator& alloc) : small_vector(other.begin(), other.end(), alloc) {}

    /**
     * @brief Copy construct from small_vector with different stack size
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to copy from
     */
    template <size_type I>
    explicit small_vector(const small_vector<T, I, Allocator>& other) : small_vector(other, alloc_traits::select_on_container_copy_construction(other.get_stored_allocator())) {}
    
    /**
     * @brief Copy constructor
     * 
     * @param other Source vector to copy from
     */
    explicit small_vector(const small_vector& other) : small_vector(other.begin(), other.end(), alloc_traits::select_on_container_copy_construction(other.get_stored_allocator())) {}

    /**
     * @brief Move construct from small_vector with different stack size
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to move from
     */
    template <size_type I>
    small_vector(small_vector<T, I, Allocator>&& other) : base(0, std::move(other.alloc_)) {
        move_init_with_other(std::move(other));
    }

    /**
     * @brief Move construct from small_vector with different stack size and allocator
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to move from
     * @param alloc The allocator to use
     */
    template <size_type I>
    small_vector(small_vector<T, I, Allocator>&& other, const Allocator& alloc) : base(0, alloc) {
        if (alloc_traits::is_always_equal::value || alloc_ == other.alloc_) {     
            move_init_with_other(std::move(other));
            return;
        }

        reallocate(other.size());
        for (size_type i = 0; i < other.size(); ++i) {
            alloc_traits::construct(alloc_, data() + i, std::move(other[i]));
            ++size_;
        }
    }

    /**
     * @brief Move assignment from small_vector with different stack size
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to move from
     * @return small_vector& Reference to this vector
     */
    template <size_type I>
    small_vector& operator=(small_vector<T, I, Allocator>&& other) {
        if constexpr (alloc_traits::propagate_on_container_move_assignment::value) { 
            deallocate();
            alloc_ = std::move(other.alloc_);
            move_init_with_other(std::move(other));
            return *this;
        }
        
        if (alloc_traits::is_always_equal::value || alloc_ == other.alloc_) {
            deallocate();
            move_init_with_other(std::move(other));
            return *this;
        }
    
        destroy_elements();
        reallocate(other.size());
        for (size_type i = 0; i < other.size(); ++i) {
            alloc_traits::construct(alloc_, data() + i, std::move(other[i]));
            ++size_;
        }

        return *this;
    }

    /**
     * @brief Copy assignment operator
     * 
     * @param other Source vector to copy from
     * @return small_vector& Reference to this vector
     */
    small_vector& operator=(const small_vector& other) {
        return operator=<N>(other);
    }

    /**
     * @brief Copy assignment from small_vector with different stack size
     * 
     * @tparam I Stack size of source vector
     * @param other Source vector to copy from
     * @return small_vector& Reference to this vector
     */
    template <size_type I>
    small_vector& operator=(const small_vector<T, I, Allocator>& other) {
        if ((alloc_traits::is_always_equal::value || alloc_ == other.get_stored_allocator()) && capacity() >= other.size()) {
            destroy_elements();
            alloc_ = other.get_stored_allocator();
            fill(other.begin(), other.end());
            return *this;
        }

        Allocator new_alloc = alloc_traits::propagate_on_container_copy_assignment::value 
                            ? other.get_stored_allocator()
                            : alloc_;
        
        small_vector tmp(other.begin(), other.end(), new_alloc);
        swap(tmp);
        alloc_ = new_alloc;

        return *this;
    }
    
    /**
     * @brief Move assignment operator
     * 
     * @param other Source vector to move from
     * @return small_vector& Reference to this vector
     */
    small_vector& operator=(small_vector&& other) {
        return operator=<N>(std::move(other));
    }

    /**
     * @brief Returns the maximum number of elements the vector can hold
     * 
     * @return size_type Maximum possible number of elements
     */
    size_type max_size() const noexcept { return alloc_traits::max_size(get_stored_allocator()); }
    
    /**
     * @brief Returns the number of elements in the vector
     * 
     * @return size_type Current number of elements
     */
    size_type size() const noexcept { return base::size(); }
    
    /**
     * @brief Returns the current allocated storage capacity
     * 
     * @return size_type Current capacity
     */
    size_type capacity() const noexcept { return base::capacity(); }
    
    /**
     * @brief Returns pointer to the underlying data array
     * 
     * @return pointer Pointer to data
     */
    pointer data() noexcept { return base::data(); }
    
    /**
     * @brief Returns const pointer to the underlying data array
     * 
     * @return const_pointer Const pointer to data
     */
    const_pointer data() const noexcept { return base::data(); }

    /**
     * @brief Increases the capacity of the vector
     * 
     * @param new_capacity New capacity (must be greater than current capacity)
     */
    void reserve(size_type new_capacity) {
        if (capacity() >= new_capacity) return;
        reallocate(new_capacity);
    }

    /**
     * @brief Adds an element to the end (copy)
     * 
     * @param value Element to add
     */
    void push_back(const value_type& value) { emplace_back(value); }
    
    /**
     * @brief Adds an element to the end (move)
     * 
     * @param value Element to add
     */
    void push_back(value_type&& value) { emplace_back(std::forward<value_type>(value)); }

    /**
     * @brief Constructs an element in-place at the end
     * 
     * @tparam Args Argument types for element construction
     * @param args Arguments to forward to element constructor
     * @return reference Reference to the inserted element
     */
    template <typename... Args> 
    reference emplace_back(Args &&... args) {
        if (size_ < capacity()) {
            alloc_traits::construct(alloc_, end(), std::forward<Args>(args)...);
            ++size_;
            return at(size_ - 1);
        }

        if constexpr (std::is_nothrow_constructible_v<T, Args...>) {
            reserve(size_ * 2 + 1);
            
            alloc_traits::construct(alloc_, end(), std::forward<Args>(args)...);
            ++size_;
            return at(size_ - 1);
        }

        small_vector tmp(alloc_);
        tmp.reserve(size_ * 2 + 1);
        tmp.fill(begin(), end());

        alloc_traits::construct(tmp.alloc_, tmp.end(), std::forward<Args>(args)...);
        ++tmp.size_;
        swap(tmp);

        return at(size_ - 1);
    }

    /**
     * @brief Constructs an element in-place at specified position
     * 
     * @tparam Args Argument types for element construction
     * @param pos Position before which to construct the element
     * @param args Arguments to forward to element constructor
     * @return iterator Iterator to the inserted element
     */
    template <typename... Args> 
    iterator emplace(const_iterator pos, Args &&... args) { 
        size_type pos_index = index_of(pos);
        if (size_ == capacity()) reserve(2 * size_ + 1);
        
        shift(pos_index, 1);
        alloc_traits::construct(alloc_, data() + pos_index, std::forward<Args>(args)...);
        return nth(pos_index);
    }
    
    /**
     * @brief Inserts an element at specified position (copy)
     * 
     * @param pos Position before which to insert
     * @param value Element to insert
     * @return iterator Iterator to the inserted element
     */
    iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }
    
    /**
     * @brief Inserts an element at specified position (move)
     * 
     * @param pos Position before which to insert
     * @param value Element to insert
     * @return iterator Iterator to the inserted element
     */
    iterator insert(const_iterator pos, T &&value) { return emplace(pos, std::forward<T>(value)); }

    /**
     * @brief Inserts multiple copies at specified position
     * 
     * @param pos Position before which to insert
     * @param count Number of copies to insert
     * @param value Value to copy
     * @return iterator Iterator to the first inserted element
     */
    iterator insert(const_iterator pos, size_type count, const T& value) {
        size_type pos_index = index_of(pos);
        if (capacity() < size_ + count) reserve(2 * size_ + count);
            
        shift(pos_index, count);
        for (size_type i = 0; i < count; ++i) 
            alloc_traits::construct(alloc_, data() + i + pos_index, value);
        
        return nth(pos_index);
    }
    
    /**
     * @brief Inserts elements from input iterator range
     * 
     * @tparam InIt Input iterator type
     * @param pos Position before which to insert
     * @param first Beginning of range
     * @param last End of range
     * @return iterator Iterator to the first inserted element
     */
    template <std::input_iterator InIt>
    requires (!std::forward_iterator<InIt>)
    iterator insert(const_iterator pos, InIt first, InIt last) {
        for (size_type i = 0; first != last; ++first)
            emplace(nth(pos + i++), *first);

        return index_of(pos);
    }
    
    /**
     * @brief Inserts elements from forward iterator range
     * 
     * @tparam FwdIt Forward iterator type
     * @param pos Position before which to insert
     * @param first Beginning of range
     * @param last End of range
     * @return iterator Iterator to the first inserted element
     */
    template <std::forward_iterator FwdIt>
    iterator insert(const_iterator pos, FwdIt first, FwdIt last) { 
        size_type count = static_cast<size_type>(std::distance(first, last));
        size_type pos_index = index_of(pos);
        if (capacity() < size_ + count) reserve(2 * size_ + count);
        

        shift(pos_index, count);
        auto it = first;

        for (size_type i = 0; i < count; ++i) 
            alloc_traits::construct(alloc_, data() + i + pos_index, *(it++));
        
        return nth(pos_index);
    }

    /**
     * @brief Inserts elements from initializer list
     * 
     * @param pos Position before which to insert
     * @param il Initializer list
     * @return iterator Iterator to the first inserted element
     */
    iterator insert(const_iterator pos, std::initializer_list<value_type> il) { return insert(pos, il.begin(), il.end()); }

    /**
     * @brief Removes the last element
     */
    void pop_back() noexcept { 
        if (empty()) return;
        alloc_traits::destroy(alloc_, end() - 1);
        --size_;
    }

    /**
     * @brief Changes the number of elements stored
     * 
     * @param new_size New size
     * @param value Value to initialize new elements with
     */
    void resize(size_type new_size, const T& value) {
        
        if (size_ >= new_size) {
            for (size_type i = new_size; i < size_; ++i)
                alloc_traits::destroy(alloc_, data() + i);

            size_ = new_size;
        }
        
        if (new_size <= capacity()) {
            size_type i = 0;
            try {
                for (; i < new_size - size_; ++i)
                    alloc_traits::construct(alloc_, end() + i, value);    
            } catch(...) {
                for (size_type j = size_; j < i; ++j) 
                    alloc_traits::destroy(alloc_, data() + j);
                throw;
            }
            size_ = new_size;
            return;
        } 
        
        small_vector tmp(alloc_);
        tmp.reserve(new_size);
        tmp.fill(begin(), end());
        tmp.fill(new_size - size_, value, size_);
        swap(tmp);
    }

    /**
     * @brief Changes the number of elements stored (default initialization)
     * 
     * @param new_size New size
     */
    void resize(size_type new_size) { resize(new_size, T{}); }
    
    /**
     * @brief Changes the number of elements stored (uninitialized)
     * 
     * @param new_size New size
     * @param dit Default initialization tag
     */
    void resize(size_type new_size, default_init_t) {
        
        if (size_ >= new_size) {resize(new_size); return;}
        if (new_size <= capacity()) {
            size_type i = 0;
            try {
                for (; i < new_size - size_; ++i)
                    alloc_traits::construct(alloc_, end() + i);    
            } catch(...) {
                for (size_type j = size_; j < i; ++j) 
                    alloc_traits::destroy(alloc_, data() + j);
                throw;
            }
            size_ = new_size;
            return;
        } 
        
        small_vector tmp(alloc_);
        tmp.reserve(new_size);
        tmp.fill(begin(), end());
        tmp.default_fill(new_size - size_, size_);
        swap(tmp);
    }

    /**
     * @brief Removes elements in range [first, last)
     * 
     * @param first Beginning of range to remove
     * @param last End of range to remove
     * @return iterator Iterator following the last removed element
     */
    iterator erase(const_iterator first, const_iterator last) {
        if (first >= last) throw std::invalid_argument("");
        if (first < begin() || last > end()) throw std::out_of_range("");
        

        size_type first_index = index_of(first);
        if (last == end()) {
            for (size_type i = first_index; i < size_; ++i) {
                alloc_traits::destroy(alloc_, data() + i);
            }
            size_ = first_index;
            return end();
        }

        size_type last_index = index_of(last);
        

        for (size_type i = first_index; i < size_ - (last_index - first_index); ++i) {
            alloc_traits::destroy(alloc_, data() + i);
            alloc_traits::construct(alloc_, data() + i, std::move_if_noexcept(at(last_index - first_index +i)));
        }

        for (size_type i = size_ - (last_index - first_index); i < size_; ++i) 
            alloc_traits::destroy(alloc_, data() + i);

        size_ -= std::distance(first, last);
        return begin() + first_index;
    }

    /**
     * @brief Removes element at specified position
     * 
     * @param to_erase Position of element to remove
     * @return iterator Iterator following the removed element
     */
    iterator erase(const_iterator to_erase) { return erase(to_erase, to_erase + 1); }

    /**
     * @brief Replaces contents with count copies of value
     * 
     * @param count Number of copies
     * @param value Value to copy
     */
    void assign(size_type count, const value_type &value) {
        if (capacity() < count) {
            small_vector tmp(count, value, alloc_);
            swap(tmp);
            return;
        }

        destroy_elements();
        fill(count, value);
    }
    
    /**
     * @brief Replaces contents with elements from forward iterator range
     * 
     * @tparam FwdIt Forward iterator type
     * @param first Beginning of range
     * @param last End of range
     */
    template <std::forward_iterator FwdIt>
    void assign(FwdIt first, FwdIt last) {
        size_type count = std::distance(first, last);

        if (capacity() < count) {
            small_vector tmp(first, last, alloc_);
            swap(tmp);
            return;
        }
        
        destroy_elements();
        fill(first, last);
    }

    /**
     * @brief Replaces contents with elements from input iterator range
     * 
     * @tparam InIt Input iterator type
     * @param first Beginning of range
     * @param last End of range
     */
    template <std::input_iterator InIt>
    requires (!std::forward_iterator<InIt>)
    void assign(InIt first, InIt last) {
        destroy_elements();
        std::copy(first, last, std::back_inserter(*this));
    }
    
    /**
     * @brief Replaces contents with elements from initializer list
     * 
     * @param init Initializer list
     */
    void assign(std::initializer_list<T> init) {
        assign(init.begin(), init.end());
    }
    
    /**
     * @brief Returns the allocator associated with the container
     * 
     * @return Allocator The allocator
     */
    Allocator get_allocator() const noexcept { return alloc_; }
    
    /**
     * @brief Returns a reference to the stored allocator
     * 
     * @return Allocator& Reference to the allocator
     */
    Allocator &get_stored_allocator() noexcept { return alloc_; }
    
    /**
     * @brief Returns a const reference to the stored allocator
     * 
     * @return const Allocator& Const reference to the allocator
     */
    const Allocator &get_stored_allocator() const noexcept { return alloc_; }
    
    /**
     * @brief Checks if the container is empty
     * 
     * @return true If container is empty
     * @return false If container is not empty
     */
    bool empty() const noexcept { return size_ == 0; }
    
    /**
     * @brief Returns iterator to the beginning
     * 
     * @return iterator Iterator to the first element
     */
    iterator begin() noexcept { return data(); }
    
    /**
     * @brief Returns const iterator to the beginning
     * 
     * @return const_iterator Const iterator to the first element
     */
    const_iterator begin() const noexcept { return data(); }
    
    /**
     * @brief Returns iterator to the end
     * 
     * @return iterator Iterator to the element following the last element
     */
    iterator end() noexcept { return data() + size_; }
    
    /**
     * @brief Returns const iterator to the end
     * 
     * @return const_iterator Const iterator to the element following the last element
     */
    const_iterator end() const noexcept { return data() + size_; }
    
    /**
     * @brief Returns reverse iterator to the beginning
     * 
     * @return reverse_iterator Reverse iterator to the last element
     */
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    
    /**
     * @brief Returns const reverse iterator to the beginning
     * 
     * @return const_reverse_iterator Const reverse iterator to the last element
     */
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    
    /**
     * @brief Returns reverse iterator to the end
     * 
     * @return reverse_iterator Reverse iterator to the element preceding the first element
     */
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    
    /**
     * @brief Returns const reverse iterator to the end
     * 
     * @return const_reverse_iterator Const reverse iterator to the element preceding the first element
     */
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    
    /**
     * @brief Returns const iterator to the beginning
     * 
     * @return const_iterator Const iterator to the first element
     */
    const_iterator cbegin() const noexcept { return begin(); };
    
    /**
     * @brief Returns const iterator to the end
     * 
     * @return const_iterator Const iterator to the element following the last element
     */
    const_iterator cend() const noexcept { return end(); };
    
    /**
     * @brief Returns const reverse iterator to the beginning
     * 
     * @return const_reverse_iterator Const reverse iterator to the last element
     */
    const_reverse_iterator crbegin() const noexcept { return rbegin(); };
    
    /**
     * @brief Returns const reverse iterator to the end
     * 
     * @return const_reverse_iterator Const reverse iterator to the element preceding the first element
     */
    const_reverse_iterator crend() const noexcept { return rend(); };
    
    /**
     * @brief Accesses specified element without bounds checking
     * 
     * @param index Position of the element
     * @return reference Reference to the element
     */
    reference operator[](size_type index) noexcept { return begin()[index]; }
    
    /**
     * @brief Accesses specified element without bounds checking (const)
     * 
     * @param index Position of the element
     * @return const_reference Const reference to the element
     */
    const_reference operator[](size_type index) const noexcept { return begin()[index]; }
    
    /**
     * @brief Returns iterator to element at specified index
     * 
     * @param index Position of the element
     * @return iterator Iterator to the element
     */
    iterator nth(size_type index) noexcept { return begin() + index; }
    
    /**
     * @brief Returns const iterator to element at specified index
     * 
     * @param index Position of the element
     * @return const_iterator Const iterator to the element
     */
    const_iterator nth(size_type index) const noexcept { return cbegin() + index; }

    /**
     * @brief Returns index of element pointed by iterator
     * 
     * @param it Iterator to the element
     * @return size_type Index of the element
     */
    size_type index_of(const_iterator it) const noexcept { return static_cast<size_type>(it - begin()); }
    
    /**
     * @brief Accesses specified element with bounds checking
     * 
     * @param index Position of the element
     * @return reference Reference to the element
     * @throws std::out_of_range If index is out of bounds
     */
    reference at(size_type index) { 
        if (index >= size_) throw std::out_of_range("oh no");

        return (*this)[index];
    }

    /**
     * @brief Accesses specified element with bounds checking (const)
     * 
     * @param index Position of the element
     * @return const_reference Const reference to the element
     * @throws std::out_of_range If index is out of bounds
     */
    const_reference at(size_type index) const {
        if (index >= size_) throw std::out_of_range("");

        return (*this)[index];
    }
    
    /**
     * @brief Accesses the first element
     * 
     * @return reference Reference to the first element
     */
    reference front() noexcept { return at(0); }
    
    /**
     * @brief Accesses the first element (const)
     * 
     * @return const_reference Const reference to the first element
     */
    const_reference front() const noexcept { return at(0); }
    
    /**
     * @brief Accesses the last element
     * 
     * @return reference Reference to the last element
     */
    reference back() noexcept { return at(size_ - 1); }
    
    /**
     * @brief Accesses the last element (const)
     * 
     * @return const_reference Const reference to the last element
     */
    const_reference back() const noexcept { return at(size_ - 1); }
    
    /**
     * @brief Reduces memory usage by freeing unused memory
     */
    void shrink_to_fit() {
        if (using_stack_storage() || size_ == capacity()) return;
        reallocate(size_);
    }
    
    /**
     * @brief Removes all elements from the container
     */
    void clear() noexcept { base::destroy_elements(); }
    
    /**
     * @brief Swaps contents with another small_vector
     * 
     * @param lhs First vector
     * @param rhs Second vector
     */
    friend void swap(small_vector& lhs, small_vector& rhs) {
        lhs.swap(rhs);
    }

private:
    void shift(size_type pos_index, size_type to_shift) {
        alloc_traits::construct(alloc_, data() + size_ + to_shift - 1, std::move_if_noexcept((*this)[size_ - 1]));
        
        for (size_type i = size_ - 1; i > pos_index; --i) {
            alloc_traits::destroy(alloc_, data() + i + to_shift - 1);
            alloc_traits::construct(alloc_, data() + i + to_shift - 1, std::move_if_noexcept((*this)[i - 1]));
        }
        size_ = size_ + to_shift;

    }

    void reallocate(size_type new_capacity) {
        base::reallocate(new_capacity); 
    }

    void fill(size_type count, const value_type &value, size_type start = 0) {
        for (size_type i = start; i < count + start; ++i) { 
            alloc_traits::construct(alloc_, data() + i, value);
            ++size_;
        }
    }
    
    template <std::input_iterator InIt>
    void fill(InIt first, InIt last, size_type start = 0) {
        size_type i = start;
        for (; first != last; ++first) {
            alloc_traits::construct(alloc_, data() + i++, *first);
            ++size_;
        }
    }
    
    void default_fill(size_type count, size_type start = 0) {
        for (size_type i = start; i < count + start; ++i) {
            alloc_traits::construct(alloc_, data() + i);
            ++size_;
        }
    }
    

    template <size_type I>
    void move_init_with_other(small_vector<T, I, Allocator>&& other) {
        if (other.using_stack_storage()) {
            reallocate(other.size());
            for (size_type i = 0; i < other.size(); ++i) {
                alloc_traits::construct(alloc_, data() + i, std::move(other[i]));
                ++size_;
            }
            return;
        } 
        
        using other_base = small_vector<T, I, Allocator>::base;

        set_heap_storage();
        std::get<typename base::heap_storage>(storage_).data_ = std::get<typename other_base::heap_storage>(other.storage_).data_; 
        std::get<typename base::heap_storage>(storage_).capacity_ = std::get<typename other_base::heap_storage>(other.storage_).capacity_;

        size_ = other.size_;
        other.size_ = 0;
        other.set_stack_storage();
    }
};
}
