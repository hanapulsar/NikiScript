#include "Lexer.h"

class Lexer {
    bool Lexer::analyze(const std::string& input) {
        tokens.clear();
        tempVarNames.clear();
        errorMsg.clear();
        errorPos = -1;

        EState state = EState::S;
        std::string buf = "";
        size_t startPos = 0;
        size_t i = 0;

        while (state != EState::E && state != EState::F) {
            char c = (i < input.size()) ? input[i] : '\0';

            switch (state) {
                case EState::S: {
                    if (std::isspace(c)) {
                        i++;
                    } else if (std::isalpha(c)) {
                        buf += c;
                        startPos = i;
                        state = EState::Ai;
                        i++;
                    } else if (std::isdigit(c)) {
                        buf += c;
                        startPos = i;
                        state = EState::Ac;
                        i++;
                    } else if (c == ':') {
                        buf += c;
                        startPos = i;
                        state = Estate::Acol;
                        i++;
                    } else if () {
                        tokens.push_back(Token(ETokenType::Delimiter, std::string(1,c), i));
                        i++;
                    } else if (c == '\0') {
                        state = EState::F;
                    } else {
                        errorMsg = "Err in Lexer in '" + std::string(1, c) +"'";
                        errorPos = static_cast<int>(i);
                        state = EState::E;
                    }
                    break;
                }
                case Estate::Ai: {

                }
                case Estate::Ac: {

                }
                case EState::Acol: {

                }

                default:
                    break;
            }
        }

        return state == EState::F;
    };
};