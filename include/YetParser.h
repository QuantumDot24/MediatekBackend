// YetParser.h
#ifndef YADRA_MTK_YET_PARSER_H
#define YADRA_MTK_YET_PARSER_H

#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>
#include "YetCompiler.h" // para YetModel

class YetParser {
public:
    // Parsea un archivo .yet y llena yet_model
    bool Parse(const std::string& filepath, YetModel& yet_model);

private:
    // Helpers de lectura
    std::string ReadString(FILE* f);
    uint32_t ReadU32(FILE* f);
    uint64_t ReadU64(FILE* f);
    uint8_t ReadU8(FILE* f);
};

#endif // YADRA_MTK_YET_PARSER_H