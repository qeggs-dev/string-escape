#include <string>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <functional>
#include <cctype>

#include <vector>
#include <algorithm>

class WrongEscapeCharacter : public std::exception {
public:
    explicit WrongEscapeCharacter(
        std::string message,
        std::string raw_string,
        unsigned line_number = 0,
        unsigned symbol_length = 0
    ) : message_(std::move(message)),
        raw_string_(std::move(raw_string)),
        index_number_(line_number),
        symbol_length_(symbol_length) {
        generate_what_text();
    }

    const char* what() const noexcept override {
        return what_text_.c_str();
    }

private:
    void generate_what_text() {
        what_text_ = message_ + " (at " + std::to_string(index_number_ + 1) + ")\n";
        
        // 添加上下文
        const std::size_t context_start = (index_number_ > 10) ? index_number_ - 10 : 0;
        const std::size_t context_length = std::min(
            static_cast<std::size_t>(20 + symbol_length_), 
            raw_string_.length() - context_start
        );
        
        if (context_start < raw_string_.length()) {
            what_text_ += raw_string_.substr(context_start, context_length) + "\n";
        }

        // 添加位置标记
        const std::size_t indent = (index_number_ > 10) ? 10 : index_number_;
        what_text_ += std::string(indent, ' ') + "^";
        if (symbol_length_ > 1) {
            what_text_ += std::string(symbol_length_ - 1, '~');
        }
    }

    std::string message_;
    unsigned index_number_;
    unsigned symbol_length_;
    std::string raw_string_;
    std::string what_text_;
};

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
                    throw WrongEscapeCharacter(
                        "Invalid escape sequence: \\ at end of string",
                        input,
                        i,
                        1
                    );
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
                        throw WrongEscapeCharacter(
                            "Invalid escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    std::string digits = find_continuous_digits(input, i + 2, hex_chars);
                    if (digits.empty()) {
                        throw WrongEscapeCharacter(
                            "Invalid escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    if ((next_char == 'x' && digits.size() != 2) ||
                        (next_char == 'u' && digits.size() != 4) ||
                        (next_char == 'U' && digits.size() != 8)) {
                        throw WrongEscapeCharacter(
                            "Invalid escape sequence: incorrect number of digits",
                            input,
                            i,
                            digits.size()
                        );
                    }
                    output += parse_hex(digits);
                    i += 2 + digits.size();
                } else if (next_char == 'o') {
                    // Octal sequence
                    if (i + 2 >= input.size()) {
                        throw WrongEscapeCharacter(
                            "Invalid \\o escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    std::string digits = find_continuous_digits(input, i + 2, octal_chars);
                    if (digits.empty()) {
                        throw WrongEscapeCharacter(
                            "Invalid \\o escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    output += parse_octal(digits);
                    i += 2 + digits.size();
                } else if (next_char == 'd') {
                    // Decimal sequence
                    if (i + 2 >= input.size()) {
                        throw WrongEscapeCharacter(
                            "Invalid \\d escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    std::string digits = find_continuous_digits(input, i + 2, int_chars);
                    if (digits.empty()) {
                        throw WrongEscapeCharacter(
                            "Invalid \\d escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    output += parse_decimal(digits);
                    i += 2 + digits.size();
                } else if (octal_chars.find(next_char) != octal_chars.end()) {
                    // Octal escape sequence starting with a digit (0-7)
                    std::string digits = find_continuous_digits(input, i + 1, octal_chars);
                    if (digits.empty()) {
                        throw WrongEscapeCharacter(
                            "Invalid \\d escape sequence: incomplete escape sequence",
                            input,
                            i,
                            2
                        );
                    }
                    output += parse_octal(digits);
                    i += 1 + digits.size();
                } else {
                    throw WrongEscapeCharacter(
                        std::string("Invalid \\") + next_char + " escape sequence: invalid character",
                        input,
                        i,
                        2
                    );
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