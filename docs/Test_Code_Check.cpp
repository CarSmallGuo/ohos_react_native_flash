#include <iostream>
#include <string>

void Greet(const std::string& name)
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
    Greet(name);

    return 0;
}
