#pragma once
#include <array>
#include <string>
#include <vector>
#include <cstdint>
namespace FnpPin {
using Bytes = std::vector<unsigned char>;
using Pepper = std::array<unsigned char, 32>;
bool newPepper(Pepper &out);
bool validPin(const std::string &pin);
bool seal(const std::string &pin, const Pepper &pepper, const Bytes &plain, Bytes &envelope);
bool open(const std::string &pin, const Pepper &pepper, const Bytes &envelope, Bytes &plain);
void wipe(Bytes &data);
void wipe(Pepper &data);
}
