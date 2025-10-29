#include "SmallVector/small_vector.hpp"
#include <gtest/gtest.h>
#include <vector>
#include <algorithm>
#include <type_traits>
#include <stdexcept>
#include <sstream>

namespace smv {

// Тестовый класс для проверки аллокатора
template<typename T>
struct TestAllocator : std::allocator<T> {
    using Base = std::allocator<T>;
    using Base::Base;
    
    template<typename U>
    struct rebind {
        using other = TestAllocator<U>;
    };
    
    // Метод для отслеживания операций
    static inline int construct_count = 0;
    static inline int destroy_count = 0;
    static inline int allocate_count = 0;
    static inline int deallocate_count = 0;
    
    template<typename U, typename... Args>
    void construct(U* p, Args&&... args) {
        ++construct_count;
        ::new(static_cast<void*>(p)) U(std::forward<Args>(args)...);
    }
    
    template<typename U>
    void destroy(U* p) {
        ++destroy_count;
        p->~U();
    }
    
    T* allocate(std::size_t n) {
        ++allocate_count;
        return Base::allocate(n);
    }
    
    void deallocate(T* p, std::size_t n) {
        ++deallocate_count;
        Base::deallocate(p, n);
    }
    
    static void reset_counts() {
        construct_count = destroy_count = allocate_count = deallocate_count = 0;
    }
};

// Тестовый класс с счетчиком для проверки исключений
struct TestType {
    static inline int copy_construct_count = 0;
    static inline int move_construct_count = 0;
    static inline int copy_assign_count = 0;
    static inline int move_assign_count = 0;
    static inline int destruct_count = 0;
    
    int value;
    bool throw_on_copy = false;
    bool throw_on_move = false;
    
    TestType(int v = 0) : value(v) {}
    
    TestType(const TestType& other) : value(other.value), throw_on_copy(other.throw_on_copy) {
        ++copy_construct_count;
        if (throw_on_copy) throw std::runtime_error("Copy failed");
    }
    
    TestType(TestType&& other) noexcept(false) : value(other.value), throw_on_move(other.throw_on_move) {
        ++move_construct_count;
        if (throw_on_move) throw std::runtime_error("Move failed");
    }
    
    TestType& operator=(const TestType& other) {
        ++copy_assign_count;
        value = other.value;
        throw_on_copy = other.throw_on_copy;
        if (throw_on_copy) throw std::runtime_error("Copy assign failed");
        return *this;
    }
    
    TestType& operator=(TestType&& other) noexcept(false) {
        ++move_assign_count;
        value = other.value;
        throw_on_move = other.throw_on_move;
        if (throw_on_move) throw std::runtime_error("Move assign failed");
        return *this;
    }
    
    ~TestType() {
        ++destruct_count;
    }
    
    static void reset_counts() {
        copy_construct_count = move_construct_count = copy_assign_count = move_assign_count = destruct_count = 0;
    }
    
    friend bool operator==(const TestType& a, const TestType& b) { return a.value == b.value; }
    friend bool operator!=(const TestType& a, const TestType& b) { return a.value != b.value; }
};

bool operator==(const TestType& a, int b) { return a.value == b; }

// Тестовые классы
class SmallVectorTest : public ::testing::Test {
protected:
    void SetUp() override {
        TestAllocator<int>::reset_counts();
        TestType::reset_counts();
    }
};

// Конструкторы
TEST_F(SmallVectorTest, DefaultConstructor) {
    small_vector<int, 5> sv;
    EXPECT_TRUE(sv.empty());
    EXPECT_EQ(sv.size(), 0);
    EXPECT_EQ(sv.capacity(), 5);
    EXPECT_TRUE(sv.using_stack_storage());
}

TEST_F(SmallVectorTest, ConstructorWithAllocator) {
    TestAllocator<int> alloc;
    small_vector<int, 5, TestAllocator<int>> sv(alloc);
    EXPECT_TRUE(sv.empty());
    EXPECT_EQ(sv.get_allocator().allocate_count, 0);
}

TEST_F(SmallVectorTest, ConstructorWithSize) {
    small_vector<int, 5> sv(3);
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(sv.capacity(), 5);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(sv[i], 0);
    }
}

TEST_F(SmallVectorTest, ConstructorWithSizeAndValue) {
    small_vector<int, 5> sv(3, 42);
    EXPECT_EQ(sv.size(), 3);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(sv[i], 42);
    }
}

TEST_F(SmallVectorTest, ConstructorWithSizeAndDefaultInit) {
    small_vector<int, 5> sv(3, default_init_t{});
    EXPECT_EQ(sv.size(), 3);
    // Значения не инициализированы, но память выделена
}

TEST_F(SmallVectorTest, ConstructorWithInitializerList) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    EXPECT_EQ(sv.size(), 5);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(sv[i], i + 1);
    }
}

TEST_F(SmallVectorTest, ConstructorWithForwardIterators) {
    std::vector<int> vec{10, 20, 30};
    small_vector<int, 5> sv(vec.begin(), vec.end());
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(sv[0], 10);
    EXPECT_EQ(sv[1], 20);
    EXPECT_EQ(sv[2], 30);
}

TEST_F(SmallVectorTest, ConstructorWithInputIterators) {
    std::istringstream iss("1 2 3");
    std::istream_iterator<int> first(iss), last;
    small_vector<int, 5> sv(first, last);
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[1], 2);
    EXPECT_EQ(sv[2], 3);
}

TEST_F(SmallVectorTest, CopyConstructorWithDifferentN) {
    small_vector<int, 3> src{1, 2, 3};
    small_vector<int, 5> dst(src);
    EXPECT_EQ(dst.size(), 3);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(dst[i], i + 1);
    }
}

// Исправленный тест для перемещения - используем только одинаковые размеры
TEST_F(SmallVectorTest, MoveConstructorWithSameSize) {
    small_vector<int, 5> src{1, 2, 3, 4, 5};
    small_vector<int, 5> dst(std::move(src));
    EXPECT_EQ(dst.size(), 5);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(dst[i], i + 1);
    }
}

// Операторы присваивания
TEST_F(SmallVectorTest, CopyAssignment) {
    small_vector<int, 5> src{1, 2, 3};
    small_vector<int, 5> dst;
    dst = src;
    EXPECT_EQ(dst.size(), 3);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(dst[i], i + 1);
    }
}

// Исправленный тест для перемещения - используем только одинаковые размеры
TEST_F(SmallVectorTest, MoveAssignmentWithSameSize) {
    small_vector<std::string, 5> src{"123", "1", "2"};
    small_vector<std::string, 5> dst;
    dst = std::move(src);
    EXPECT_EQ(dst.size(), 3);
    
    EXPECT_EQ(dst[0], "123");
    EXPECT_EQ(dst[1], "1");
    EXPECT_EQ(dst[2], "2");
}

// Доступ к элементам
TEST_F(SmallVectorTest, ElementAccess) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    // operator[]
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[4], 5);
    sv[2] = 10;
    EXPECT_EQ(sv[2], 10);
    
    // at()
    EXPECT_EQ(sv.at(0), 1);
    EXPECT_THROW(sv.at(10), std::out_of_range);
    
    // front() и back()
    EXPECT_EQ(sv.front(), 1);
    EXPECT_EQ(sv.back(), 5);
    sv.front() = 0;
    sv.back() = 6;
    EXPECT_EQ(sv.front(), 0);
    EXPECT_EQ(sv.back(), 6);
    
    // data()
    int* data_ptr = sv.data();
    EXPECT_EQ(data_ptr[0], 0);
    EXPECT_EQ(data_ptr[4], 6);
}

// Итераторы
TEST_F(SmallVectorTest, Iterators) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    // Forward iterators
    int sum = 0;
    for (auto it = sv.begin(); it != sv.end(); ++it) {
        sum += *it;
    }
    EXPECT_EQ(sum, 15);
    
    // Const iterators
    const auto& csv = sv;
    sum = 0;
    for (auto it = csv.begin(); it != csv.end(); ++it) {
        sum += *it;
    }
    EXPECT_EQ(sum, 15);
    
    // Reverse iterators
    sum = 0;
    for (auto it = sv.rbegin(); it != sv.rend(); ++it) {
        sum += *it;
    }
    EXPECT_EQ(sum, 15);
    
    // Range-based for loop
    sum = 0;
    for (int val : sv) {
        sum += val;
    }
    EXPECT_EQ(sum, 15);
}

// Модификаторы
TEST_F(SmallVectorTest, PushBack) {
    small_vector<int, 3> sv;
    
    sv.push_back(1);
    EXPECT_EQ(sv.size(), 1);
    EXPECT_EQ(sv[0], 1);
    
    sv.push_back(2);
    EXPECT_EQ(sv.size(), 2);
    EXPECT_EQ(sv[1], 2);
    
    // Переход на кучу
    sv.push_back(3);
    sv.push_back(4);
    EXPECT_EQ(sv.size(), 4);
    EXPECT_EQ(sv[3], 4);
    EXPECT_TRUE(sv.using_heap_storage());
}

TEST_F(SmallVectorTest, EmplaceBack) {
    small_vector<std::pair<int, int>, 3> sv;
    
    sv.emplace_back(1, 2);
    EXPECT_EQ(sv.size(), 1);
    EXPECT_EQ(sv[0].first, 1);
    EXPECT_EQ(sv[0].second, 2);
    
    sv.emplace_back(3, 4);
    EXPECT_EQ(sv.size(), 2);
    EXPECT_EQ(sv[1].first, 3);
    EXPECT_EQ(sv[1].second, 4);
}

TEST_F(SmallVectorTest, InsertSingleElement) {
    small_vector<int, 5> sv{1, 2, 4, 5};
    
    auto it = sv.insert(sv.begin() + 2, 3);
    EXPECT_EQ(sv.size(), 5);
    EXPECT_EQ(*it, 3);
    EXPECT_EQ(sv[2], 3);
    
    // Проверка порядка элементов
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(sv[i], i + 1);
    }
}

TEST_F(SmallVectorTest, InsertMultipleElements) {
    small_vector<int, 10> sv{1, 5, 6};
    
    auto it = sv.insert(sv.begin() + 1, 3, 2); // Вставить три двойки
    EXPECT_EQ(sv.size(), 6);
    EXPECT_EQ(*it, 2);
    
    EXPECT_EQ(sv[0], 1);
    for (int i = 1; i < 4; ++i) {
        EXPECT_EQ(sv[i], 2);
    }
    EXPECT_EQ(sv[4], 5);
    EXPECT_EQ(sv[5], 6);
}

TEST_F(SmallVectorTest, InsertRange) {
    small_vector<int, 10> sv{1, 5};
    std::vector<int> to_insert{2, 3, 4};
    
    auto it = sv.insert(sv.begin() + 1, to_insert.begin(), to_insert.end());
    EXPECT_EQ(sv.size(), 5);
    EXPECT_EQ(*it, 2);
    
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(sv[i], i + 1);
    }
}

TEST_F(SmallVectorTest, Emplace) {
    small_vector<std::pair<int, int>, 5> sv;
    sv.emplace_back(1, 1);
    sv.emplace_back(3, 3);
    
    auto it = sv.emplace(sv.begin() + 1, 2, 2);
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(it->first, 2);
    EXPECT_EQ(it->second, 2);
    
    EXPECT_EQ(sv[0].first, 1);
    EXPECT_EQ(sv[1].first, 2);
    EXPECT_EQ(sv[2].first, 3);
}

TEST_F(SmallVectorTest, EraseSingleElement) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    auto it = sv.erase(sv.begin() + 2);
    EXPECT_EQ(sv.size(), 4);
    EXPECT_EQ(*it, 4);
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[1], 2);
    EXPECT_EQ(sv[2], 4);
    EXPECT_EQ(sv[3], 5);
}

TEST_F(SmallVectorTest, EraseRange) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    auto it = sv.erase(sv.begin() + 1, sv.begin() + 3);
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(*it, 4);
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[1], 4);
    EXPECT_EQ(sv[2], 5);
}

TEST_F(SmallVectorTest, PopBack) {
    small_vector<int, 5> sv{1, 2, 3};
    
    sv.pop_back();
    EXPECT_EQ(sv.size(), 2);
    EXPECT_EQ(sv.back(), 2);
    
    sv.pop_back();
    EXPECT_EQ(sv.size(), 1);
    EXPECT_EQ(sv.back(), 1);
    
    sv.pop_back();
    EXPECT_TRUE(sv.empty());
}

TEST_F(SmallVectorTest, Resize) {
    small_vector<int, 5> sv{1, 2, 3};
    
    // Увеличить размер
    sv.resize(5, 10);
    EXPECT_EQ(sv.size(), 5);
    EXPECT_EQ(sv[3], 10);
    EXPECT_EQ(sv[4], 10);
    
    // Уменьшить размер
    sv.resize(2);
    EXPECT_EQ(sv.size(), 2);
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[1], 2);
}

TEST_F(SmallVectorTest, ResizeWithDefaultInit) {
    small_vector<int, 5> sv{1, 2, 3};
    
    sv.resize(5, default_init_t{});
    EXPECT_EQ(sv.size(), 5);
    // Значения не инициализированы, но размер увеличен
}

// Управление памятью
TEST_F(SmallVectorTest, Reserve) {
    small_vector<int, 3> sv;
    
    // Резервирование в пределах stack storage
    sv.reserve(3);
    EXPECT_EQ(sv.capacity(), 3);
    EXPECT_TRUE(sv.using_stack_storage());
    
    // Резервирование больше stack storage
    sv.reserve(10);
    EXPECT_GE(sv.capacity(), 10);
    EXPECT_TRUE(sv.using_heap_storage());
}

TEST_F(SmallVectorTest, ShrinkToFit) {
    small_vector<int, 3> sv;
    
    // Заполняем больше stack storage
    for (int i = 0; i < 5; ++i) {
        sv.push_back(i);
    }
    
    EXPECT_TRUE(sv.using_heap_storage());
    auto old_capacity = sv.capacity();
    
    sv.shrink_to_fit();
    EXPECT_EQ(sv.capacity(), sv.size());
    EXPECT_LT(sv.capacity(), old_capacity);
}

TEST_F(SmallVectorTest, Clear) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    sv.clear();
    EXPECT_TRUE(sv.empty());
    EXPECT_EQ(sv.size(), 0);
    EXPECT_GE(sv.capacity(), 5); // Capacity не должен уменьшиться после clear
}

// Присваивание
TEST_F(SmallVectorTest, AssignCountAndValue) {
    small_vector<int, 5> sv;
    
    sv.assign(3, 42);
    EXPECT_EQ(sv.size(), 3);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(sv[i], 42);
    }
}

TEST_F(SmallVectorTest, AssignRange) {
    small_vector<int, 5> sv;
    std::vector<int> src{10, 20, 30};
    
    sv.assign(src.begin(), src.end());
    EXPECT_EQ(sv.size(), 3);
    EXPECT_EQ(sv[0], 10);
    EXPECT_EQ(sv[1], 20);
    EXPECT_EQ(sv[2], 30);
}

TEST_F(SmallVectorTest, AssignInitializerList) {
    small_vector<int, 5> sv;
    
    sv.assign({1, 2, 3, 4, 5});
    EXPECT_EQ(sv.size(), 5);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(sv[i], i + 1);
    }
}

// Обмен - исправленный тест с одинаковыми размерами
TEST_F(SmallVectorTest, Swap) {
    small_vector<int, 5> sv1{1, 2, 3};
    small_vector<int, 5> sv2{4, 5, 6, 7};
    
    swap(sv1, sv2);
    
    EXPECT_EQ(sv1.size(), 4);
    EXPECT_EQ(sv1[0], 4);
    EXPECT_EQ(sv1[3], 7);
    
    EXPECT_EQ(sv2.size(), 3);
    EXPECT_EQ(sv2[0], 1);
    EXPECT_EQ(sv2[2], 3);
}

// Управление памятью
TEST_F(SmallVectorTest, MemoryManagement) {
    // Проверка перехода с stack на heap
    small_vector<int, 3> sv;
    
    // Заполняем stack storage
    for (int i = 0; i < 3; ++i) {
        sv.push_back(i);
        EXPECT_TRUE(sv.using_stack_storage());
    }
    
    // Переходим на heap storage
    sv.push_back(3);
    EXPECT_TRUE(sv.using_heap_storage());
    
    // Очищаем и проверяем возврат на stack storage
    sv.clear();
    // После clear storage type не меняется автоматически
}

// Аллокатор
TEST_F(SmallVectorTest, AllocatorUsage) {
    using TestSmallVector = small_vector<int, 3, TestAllocator<int>>;
    TestAllocator<int>::reset_counts();
    
    {
        TestSmallVector sv;
        sv.push_back(1);
        sv.push_back(2);
        sv.push_back(3);
        
        // Все еще на stack storage - аллокация не нужна
        EXPECT_EQ(TestAllocator<int>::allocate_count, 0);
        
        // Переход на heap
        sv.push_back(4);
        EXPECT_GT(TestAllocator<int>::allocate_count, 0);
    }
    
    // Проверяем, что деаллокация произошла
    EXPECT_GT(TestAllocator<int>::deallocate_count, 0);
}

// Исключения
TEST_F(SmallVectorTest, ExceptionSafety) {
    TestType::reset_counts();
    
    small_vector<TestType, 3> sv;
    sv.emplace_back(1);
    sv.emplace_back(2);
    
    // Элемент, который бросает исключение при копировании
    TestType bad_value(3);
    bad_value.throw_on_copy = true;
    
    // Попытка вставить элемент, который бросает исключение
    EXPECT_THROW(sv.push_back(bad_value), std::runtime_error);
    
    // Проверяем, что состояние контейнера остается корректным
    EXPECT_EQ(sv.size(), 2);
    EXPECT_EQ(sv[0], 1);
    EXPECT_EQ(sv[1], 2);
}

// Дополнительные тесты
TEST_F(SmallVectorTest, MaxSize) {
    small_vector<int, 5> sv;
    EXPECT_GT(sv.max_size(), 0);
}

TEST_F(SmallVectorTest, Empty) {
    small_vector<int, 5> sv;
    EXPECT_TRUE(sv.empty());
    
    sv.push_back(1);
    EXPECT_FALSE(sv.empty());
    
    sv.pop_back();
    EXPECT_TRUE(sv.empty());
}

TEST_F(SmallVectorTest, NthAndIndexOf) {
    small_vector<int, 5> sv{1, 2, 3, 4, 5};
    
    EXPECT_EQ(sv.nth(2), sv.begin() + 2);
    EXPECT_EQ(sv.index_of(sv.begin() + 2), 2);
}


TEST_F(SmallVectorTest, CopyBetweenDifferentStackSizes) {
    small_vector<int, 3> src{1, 2, 3};
    small_vector<int, 5> dst(src);
    
    EXPECT_EQ(dst.size(), 3);
    EXPECT_EQ(dst[0], 1);
    EXPECT_EQ(dst[1], 2);
    EXPECT_EQ(dst[2], 3);
    EXPECT_EQ(src.size(), 3); // Источник не должен измениться
}

} // namespace smv

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
