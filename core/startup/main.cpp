#include "BSP/interface/core/startup.hpp"
#include "NomadOS/core/startup/startup.hpp"

int main() {
    os::start(&bsp::initCore, &bsp::initPeripherals);
}
