#include <string>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <functional>
#include <cctype>

class StringEscaper {
private:
    const std::unordered_map<char, std::function<char()>> simple_escapes = {
        {'0', []() { return '\0'; }},
        {'n', []() { return '\n'; }},
        {'r', []() { return '\r'; }},
        {'t', []() { return '\t'; }},
        {'\\', []() { return '\\'; }},
        {'\"', []() { return '\"'; }},
        {'\'', []() { return '\''; }},
        {'a', []() { return '\a'; }},
        {'b', []() { return '\b'; }},
        {'f', []() { return '\f'; }},
        {'v', []() { return '\v'; }},
        {'e', []() { return '\x1b'; }}
    };

    const std::unordered_set<char> int_chars = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
    const std::unordered_set<char> octal_chars = {'0', '1', '2', '3', '4', '5', '6', '7'};
    const std::unordered_set<char> hex_chars = {
        '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
        'a', 'b', 'c', 'd', 'e', 'f',
        'A', 'B', 'C', 'D', 'E', 'F'
    };

    std::string find_continuous_digits(const std::string& str, size_t start, const std::unordered_set<char>& valid_digits) {
        std::string output;
        for (size_t i = start; i < str.size(); ++i) {
            char c = str[i];
            if (valid_digits.find(c) != valid_digits.end()) {
                output += c;
            } else {
                break;
            }
        }
        return output;
    }

    char parse_hex(const std::string& digits) {
        return static_cast<char>(std::stoi(digits, nullptr, 16));
    }

    char parse_octal(const std::string& digits) {
        return static_cast<char>(std::stoi(digits, nullptr, 8));
    }

    char parse_decimal(const std::string& digits) {
        return static_cast<char>(std::stoi(digits, nullptr, 10));
    }

public:
    std::string escape_string(const std::string& input) {
        std::string output;
        output.reserve(input.size()); // Reserve space for optimization

        for (size_t i = 0; i < input.size(); ) {
            char c = input[i];
            if (c == '\\') {
                if (i + 1 >= input.size()) {
                    throw std::runtime_error("Invalid escape sequence at end of string");
                }

                char next_char = input[i + 1];
                auto simple_it = simple_escapes.find(next_char);
                if (simple_it != simple_escapes.end()) {
                    // Special handling for \0 followed by octal digits
                    if (next_char == '0' && i + 2 < input.size() && octal_chars.find(input[i + 2]) != octal_chars.end()) {
                        std::string digits = find_continuous_digits(input, i + 2, octal_chars);
                        std::string full_octal = "0" + digits;
                        output += parse_octal(full_octal);
                        i += 2 + digits.size();
                        continue;
                    }
                    output += simple_it->second();
                    i += 2;
                } else if (next_char == 'x' || next_char == 'u' || next_char == 'U') {
                    // Hex sequences
                    if (i + 2 >= input.size()) {
                        throw std::runtime_error("Invalid escape sequence at position " + std::to_string(i));
                    }
                    std::string digits = find_continuous_digits(input, i + 2, hex_chars);
                    if (digits.empty()) {
                        throw std::runtime_error("Invalid \\" + std::string(1, next_char) + " escape sequence at position " + std::to_string(i));
                    }
                    if ((next_char == 'x' && digits.size() != 2) ||
                        (next_char == 'u' && digits.size() != 4) ||
                        (next_char == 'U' && digits.size() != 8)) {
                        throw std::runtime_error("\\" + std::string(1, next_char) + " escape sequence requires exactly " + 
                            (next_char == 'x' ? "2" : (next_char == 'u' ? "4" : "8")) + " hex digits");
                    }
                    output += parse_hex(digits);
                    i += 2 + digits.size();
                } else if (next_char == 'o') {
                    // Octal sequence
                    if (i + 2 >= input.size()) {
                        throw std::runtime_error("Invalid \\o escape sequence at position " + std::to_string(i));
                    }
                    std::string digits = find_continuous_digits(input, i + 2, octal_chars);
                    if (digits.empty()) {
                        throw std::runtime_error("Invalid \\o escape sequence at position " + std::to_string(i));
                    }
                    output += parse_octal(digits);
                    i += 2 + digits.size();
                } else if (next_char == 'd') {
                    // Decimal sequence
                    if (i + 2 >= input.size()) {
                        throw std::runtime_error("Invalid \\d escape sequence at position " + std::to_string(i));
                    }
                    std::string digits = find_continuous_digits(input, i + 2, int_chars);
                    if (digits.empty()) {
                        throw std::runtime_error("Invalid \\d escape sequence at position " + std::to_string(i));
                    }
                    output += parse_decimal(digits);
                    i += 2 + digits.size();
                } else if (octal_chars.find(next_char) != octal_chars.end()) {
                    // Octal escape sequence starting with a digit (0-7)
                    std::string digits = find_continuous_digits(input, i + 1, octal_chars);
                    if (digits.empty()) {
                        throw std::runtime_error("Invalid octal escape sequence at position " + std::to_string(i));
                    }
                    output += parse_octal(digits);
                    i += 1 + digits.size();
                } else {
                    throw std::runtime_error("Invalid escape character: '\\" + std::string(1, next_char) + "' at position " + std::to_string(i));
                }
            } else {
                output += c;
                i++;
            }
        }
        return output;
    }
};

// Main program similar to escape.py
#include <iostream>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc > 1) {
        StringEscaper escaper;
        try {
            // Combine arguments similar to shlex.join
            std::string combined;
            for (int i = 1; i < argc; ++i) {
                if (combined.find(" ") != std::string::npos){
                    combined = "\"" + combined + "\"";
                }
                if (i > 1) combined += " ";
                combined += argv[i];
            }
            std::cout << escaper.escape_string(combined);
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return 1;
        }
    }
    else {
        std::string input;
        std::string output;
        while (std::getline(std::cin, input)) {
            try {
                StringEscaper escaper;
                output = escaper.escape_string(input);
                std::cout << output;
            } catch (const std::exception& e) {
                std::cerr << "Error: " << e.what() << std::endl;
                return 1;
            }
        }
    }
    return 0;
}