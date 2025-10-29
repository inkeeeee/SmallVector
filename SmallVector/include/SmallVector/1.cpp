#include "small_vector.hpp"
#include <iostream>
using namespace smv;

int main() {
    small_vector<int, 5> a{};
    small_vector<int, 5> b(a);
    std::vector<int> c = {1, 2 ,3};
    c.resize(2);
    std::cout << c.size() << std::endl;
}
