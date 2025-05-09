#include <iostream>
#include <string>

void greet(const std::string& name)
{
    if (!name.empty())
    {
        std::cout << "Hello, " << name << "!" << std::endl;
    }
    else
    {
        std::cout << "Hello, World!" << std::endl;
    }
}

int main()
{
    std::string name;
    std::cout << "Enter your name: ";
    std::getline(std::cin, name);
    greet(name);

    return 0;
}
