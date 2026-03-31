#include <iostream>
#include <string>
#include <vector>
#include <stack>
#include <unordered_map>
#include <cmath>
#include <stdexcept>

using namespace std;

enum class TokenType { Number, Operator, LeftParen, RightParen };

struct Token {
    TokenType type;
    string value;
    Token(TokenType t, const string& v) : type(t), value(v) {}
};

struct OperatorInfo {
    int precedence;
    char associativity; // 'l' for left, 'r' for right
};

vector<Token> tokenize(const string& input) {
    vector<Token> tokens;
    size_t i = 0;
    while (i < input.size()) {
        if (isspace(input[i])) {
            ++i;
            continue;
        }

        if (isdigit(input[i]) || input[i] == '.') {
            string num_str;
            bool has_decimal = false;
            while (i < input.size() && (isdigit(input[i]) || input[i] == '.')) {
                if (input[i] == '.') {
                    if (has_decimal) throw invalid_argument("Invalid number format");
                    has_decimal = true;
                }
                num_str += input[i];
                ++i;
            }
            tokens.emplace_back(TokenType::Number, num_str);
        }
        else if (input[i] == '(') {
            tokens.emplace_back(TokenType::LeftParen, "(");
            ++i;
        }
        else if (input[i] == ')') {
            tokens.emplace_back(TokenType::RightParen, ")");
            ++i;
        }
        else if (string("+-*/^").find(input[i]) != string::npos) {
            tokens.emplace_back(TokenType::Operator, string(1, input[i]));
            ++i;
        }
        else {
            throw invalid_argument("Invalid character: " + string(1, input[i]));
        }
    }
    return tokens;
}

OperatorInfo get_op_info(const string& op) {
    static const unordered_map<string, OperatorInfo> op_map = {
        {"+", {1, 'l'}}, {"-", {1, 'l'}},
        {"*", {2, 'l'}}, {"/", {2, 'l'}},
        {"^", {4, 'r'}}, {"u", {3, 'r'}} // unary minus
    };
    auto it = op_map.find(op);
    if (it == op_map.end()) throw invalid_argument("Unknown operator: " + op);
    return it->second;
}

vector<Token> shunting_yard(const vector<Token>& tokens) {
    vector<Token> output;
    stack<Token> op_stack;
    enum class PrevType { None, Number, Operator, Paren };
    PrevType prev = PrevType::None;

    for (const Token& token : tokens) {
        if (token.type == TokenType::Number) {
            output.push_back(token);
            prev = PrevType::Number;
        }
        else if (token.type == TokenType::LeftParen) {
            op_stack.push(token);
            prev = PrevType::Paren;
        }
        else if (token.type == TokenType::RightParen) {
            while (!op_stack.empty() && op_stack.top().type != TokenType::LeftParen) {
                output.push_back(op_stack.top());
                op_stack.pop();
            }
            if (op_stack.empty()) throw invalid_argument("Mismatched parentheses");
            op_stack.pop();
            prev = PrevType::Paren;
        }
        else if (token.type == TokenType::Operator) {
            Token op_token = token;
            if (token.value == "-" && 
               (prev == PrevType::None || prev == PrevType::Operator || prev == PrevType::Paren)) {
                op_token.value = "u"; // Unary minus
            }

            OperatorInfo op_info = get_op_info(op_token.value);
            while (!op_stack.empty() && op_stack.top().type != TokenType::LeftParen) {
                Token stack_top = op_stack.top();
                OperatorInfo stack_info = get_op_info(stack_top.value);
                if ((op_info.associativity == 'l' && op_info.precedence <= stack_info.precedence) ||
                    (op_info.associativity == 'r' && op_info.precedence < stack_info.precedence)) {
                    output.push_back(stack_top);
                    op_stack.pop();
                }
                else break;
            }
            op_stack.push(op_token);
            prev = PrevType::Operator;
        }
    }

    while (!op_stack.empty()) {
        if (op_stack.top().type == TokenType::LeftParen) throw invalid_argument("Mismatched parentheses");
        output.push_back(op_stack.top());
        op_stack.pop();
    }
    return output;
}

double evaluate_postfix(const vector<Token>& postfix) {
    stack<double> stack;
    for (const Token& token : postfix) {
        if (token.type == TokenType::Number) {
            stack.push(stod(token.value));
        }
        else if (token.type == TokenType::Operator) {
            if (token.value == "u") {
                if (stack.empty()) throw invalid_argument("Invalid expression");
                double a = stack.top(); stack.pop();
                stack.push(-a);
            }
            else {
                if (stack.size() < 2) throw invalid_argument("Invalid expression");
                double b = stack.top(); stack.pop();
                double a = stack.top(); stack.pop();
                if (token.value == "+") stack.push(a + b);
                else if (token.value == "-") stack.push(a - b);
                else if (token.value == "*") stack.push(a * b);
                else if (token.value == "/") {
                    if (b == 0) throw invalid_argument("Division by zero");
                    stack.push(a / b);
                }
                else if (token.value == "^") stack.push(pow(a, b));
                else throw invalid_argument("Unknown operator");
            }
        }
    }
    if (stack.size() != 1) throw invalid_argument("Invalid expression");
    return stack.top();
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " \"expression\"" << endl;
        return 1;
    }

    try {
        string expr = argv[1];
        auto tokens = tokenize(expr);
        auto postfix = shunting_yard(tokens);
        double result = evaluate_postfix(postfix);
        cout << result << endl;
    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
    return 0;
}