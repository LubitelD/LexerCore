#include "pch.h"
#include "C:\C++\RPP\msvp\msvp1\LexerCore\LexerCore\Lexer.h"
#include "CppUnitTest.h"
#include <vector>
#include <string>
#include <sstream>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// ---- ToString-спеціалізація для TokenType, щоб Assert::AreEqual гарно його друкував ----
// ToString<std::string> вже є вбудована у CppUnitTestFramework, тому власну НЕ оголошуємо.
namespace Microsoft {
    namespace VisualStudio {
        namespace CppUnitTestFramework {
            template<> inline std::wstring ToString<TokenType>(const TokenType& t) {
                std::string n = typeName(t);
                return std::wstring(n.begin(), n.end());
            }
        }
    }
}

namespace LexerTests
{
    TEST_CLASS(LexerTestSuite)
    {
    private:
        // --- елемент fixture: спільний об'єкт лексера для всіх тестів ---
        Lexer* fixtureLexer = nullptr;

        // допоміжний метод: лексувати рядок і повернути токени
        static std::vector<Token> Run(const std::string& src) {
            Lexer lx(src);
            lx.tokenize();
            return lx.tokens;
        }

        // допоміжний метод: зібрати лише типи (без EOF) у колекцію
        static std::vector<TokenType> Types(const std::vector<Token>& toks) {
            std::vector<TokenType> r;
            for (const auto& t : toks)
                if (t.type != TokenType::END_OF_FILE) r.push_back(t.type);
            return r;
        }

    public:
        // ===================== SETUP / TEARDOWN (fixture) =====================
        TEST_METHOD_INITIALIZE(Setup) {
            // викликається перед КОЖНИМ тестом
            fixtureLexer = new Lexer("");
        }

        TEST_METHOD_CLEANUP(Teardown) {
            // викликається після КОЖНОГО тесту
            delete fixtureLexer;
            fixtureLexer = nullptr;
        }

        // Використання об'єкта з fixture
        TEST_METHOD(Fixture_FreshLexer_IsAtEof) {
            Assert::IsTrue(fixtureLexer->eof());          // Assert #1: IsTrue
            Assert::AreEqual(1, fixtureLexer->line);      // Assert: AreEqual(int)
        }

        // ===================== ПАРАМЕТРИЗОВАНІ ТЕСТИ =====================
        // Параметризація реалізована як data-driven цикл по наборі вхідних даних.

        TEST_METHOD(Keywords_AreParameterized) {
            std::vector<std::string> keywords = {
                "if", "else", "while", "for", "function", "return", "const", "class", "let", "await"
            };
            for (const auto& kw : keywords) {
                auto toks = Run(kw);
                std::wstring msg = L"keyword=" + std::wstring(kw.begin(), kw.end());
                Assert::AreEqual(TokenType::KEYWORD, toks[0].type, msg.c_str());
                Assert::AreEqual(kw, toks[0].lexeme, msg.c_str());   // складний assert для рядка
            }
        }

        TEST_METHOD(Numbers_AreParameterized) {
            std::vector<std::string> numbers = {
                "0", "123", "3.14", ".5", "42.", "1e10", "2.5e-3", "0xFF", "0XdeadBEEF"
            };
            for (const auto& n : numbers) {
                auto toks = Run(n);
                std::wstring msg = L"number=" + std::wstring(n.begin(), n.end());
                Assert::AreEqual(TokenType::NUMBER, toks[0].type, msg.c_str());
            }
        }

        // ===================== ТЕСТ ВИНЯТКУ =====================
        TEST_METHOD(ReadFileAll_Throws_WhenFileMissing) {
            // Assert #: ExpectException — readFileAll кидає runtime_error для неіснуючого файлу
            Assert::ExpectException<std::runtime_error>([]() {
                readFileAll("definitely_missing_file__9d8f7.xyz");
                });
        }

        TEST_METHOD(ReadFileAll_Throws_AndIsNotRuntimeOk) {
            bool thrown = false;
            try {
                readFileAll("another_missing_file__a1b2.xyz");
            }
            catch (const std::runtime_error&) {
                thrown = true;
            }
            Assert::IsTrue(thrown);   // виняток дійсно стався
        }

        // ===================== СКЛАДНИЙ ASSERT ДЛЯ РЯДКА =====================
        TEST_METHOD(String_LexemePreservesExactContent) {
            auto toks = Run("\"hello world\"");
            Assert::AreEqual(TokenType::STRING, toks[0].type);
            // складний assert: повне порівняння std::string зі збереженням лапок
            Assert::AreEqual(std::string("\"hello world\""), toks[0].lexeme);
        }

        TEST_METHOD(String_WithEscapeSequence_IsConsumed) {
            auto toks = Run("\"a\\\"b\"");   // рядок:  "a\"b"
            Assert::AreEqual(TokenType::STRING, toks[0].type);
            Assert::AreEqual((size_t)6, toks[0].lexeme.size());
        }

        // ===================== СКЛАДНИЙ ASSERT ДЛЯ КОЛЕКЦІЇ =====================
        TEST_METHOD(TokenSequence_MatchesExpectedCollection) {
            auto toks = Run("let x = 42;");
            auto actual = Types(toks);

            std::vector<TokenType> expected = {
                TokenType::KEYWORD,     // let
                TokenType::IDENTIFIER,  // x
                TokenType::OPERATOR,    // =
                TokenType::NUMBER,      // 42
                TokenType::PUNCTUATOR   // ;
            };

            // складний assert для колекції: однаковий розмір + поелементна рівність
            Assert::AreEqual(expected.size(), actual.size(), L"different token count");
            for (size_t k = 0; k < expected.size(); ++k) {
                std::wstring msg = L"index=" + std::to_wstring(k);
                Assert::AreEqual(expected[k], actual[k], msg.c_str());
            }
        }

        TEST_METHOD(Lexemes_CollectIntoExpectedList) {
            auto toks = Run("a+b");
            std::vector<std::string> lexemes;
            for (const auto& t : toks)
                if (t.type != TokenType::END_OF_FILE) lexemes.push_back(t.lexeme);

            std::vector<std::string> expected = { "a", "+", "b" };
            Assert::AreEqual(expected.size(), lexemes.size());
            for (size_t k = 0; k < expected.size(); ++k)
                Assert::AreEqual(expected[k], lexemes[k]);
        }

        // ===================== ІДЕНТИФІКАТОРИ / КЛЮЧОВІ СЛОВА =====================
        TEST_METHOD(Identifier_IsNotKeyword) {
            auto toks = Run("myVariable$_1");
            Assert::AreEqual(TokenType::IDENTIFIER, toks[0].type);
            Assert::AreNotEqual(TokenType::KEYWORD, toks[0].type);   // Assert: AreNotEqual
            Assert::AreEqual(std::string("myVariable$_1"), toks[0].lexeme);
        }

        // ===================== КОМЕНТАРІ =====================
        TEST_METHOD(SingleLineComment_IsComment) {
            auto toks = Run("// hello\n");
            Assert::AreEqual(TokenType::COMMENT, toks[0].type);
        }

        TEST_METHOD(MultiLineComment_Closed_IsComment) {
            auto toks = Run("/* multi\n line */");
            Assert::AreEqual(TokenType::COMMENT, toks[0].type);
            Assert::IsFalse(toks[0].message.size() > 0);   // Assert: IsFalse (немає помилки)
        }

        TEST_METHOD(MultiLineComment_Unterminated_IsError) {
            auto toks = Run("/* not closed");
            Assert::AreEqual(TokenType::ERROR, toks[0].type);
            Assert::AreEqual(std::string("Unterminated comment"), toks[0].message);
        }

        // ===================== РЯДКИ: ПОМИЛКИ ТА CHAR =====================
        TEST_METHOD(UnterminatedString_IsError) {
            auto toks = Run("\"abc");
            Assert::AreEqual(TokenType::ERROR, toks[0].type);
            Assert::IsFalse(toks[0].message.empty());      // повідомлення про помилку присутнє
        }

        TEST_METHOD(SingleQuoted_OneChar_IsChar) {
            auto toks = Run("'a'");
            Assert::AreEqual(TokenType::CHAR, toks[0].type);
        }

        TEST_METHOD(SingleQuoted_ManyChars_IsString) {
            auto toks = Run("'abc'");
            Assert::AreEqual(TokenType::STRING, toks[0].type);
        }

        TEST_METHOD(TemplateLiteral_AllowsNewline) {
            auto toks = Run("`line1\nline2`");
            Assert::AreEqual(TokenType::STRING, toks[0].type);
        }

        // ===================== ЧИСЛА: ПОМИЛКИ =====================
        TEST_METHOD(InvalidHex_IsError) {
            auto toks = Run("0x");
            Assert::AreEqual(TokenType::ERROR, toks[0].type);
            Assert::AreEqual(std::string("Invalid hex literal"), toks[0].message);
        }

        TEST_METHOD(InvalidExponent_IsError) {
            auto toks = Run("1e+");
            Assert::AreEqual(TokenType::ERROR, toks[0].type);
        }

        // ===================== ДИРЕКТИВИ =====================
        TEST_METHOD(Directive_AtColumn1_IsDirective) {
            auto toks = Run("#include <x>\n");
            Assert::AreEqual(TokenType::DIRECTIVE, toks[0].type);
        }

        TEST_METHOD(Hash_NotAtColumn1_IsNotDirective) {
            auto toks = Run("a #");
            Assert::AreNotEqual(TokenType::DIRECTIVE, toks[1].type);
        }

        // ===================== ОПЕРАТОРИ / ПУНКТУАТОРИ =====================
        TEST_METHOD(GreedyOperator_MatchesLongest) {
            auto toks = Run(">>>=");
            Assert::AreEqual(TokenType::OPERATOR, toks[0].type);
            Assert::AreEqual(std::string(">>>="), toks[0].lexeme);
            Assert::AreEqual((size_t)1, Types(toks).size());   // саме один токен
        }

        TEST_METHOD(Punctuators_AreClassified) {
            auto toks = Run("();");
            Assert::AreEqual(TokenType::PUNCTUATOR, toks[0].type);
            Assert::AreEqual(TokenType::PUNCTUATOR, toks[1].type);
            Assert::AreEqual(TokenType::PUNCTUATOR, toks[2].type);
        }

        TEST_METHOD(UnknownSymbol_IsError) {
            auto toks = Run("@");
            Assert::AreEqual(TokenType::ERROR, toks[0].type);
            Assert::AreEqual(std::string("Unknown symbol"), toks[0].message);
        }

        // ===================== EOF =====================
        TEST_METHOD(Eof_TokenIsAppended) {
            auto toks = Run("x");
            Assert::AreEqual(TokenType::END_OF_FILE, toks.back().type);
        }

        TEST_METHOD(EmptyInput_OnlyEof) {
            auto toks = Run("");
            Assert::AreEqual((size_t)1, toks.size());
            Assert::AreEqual(TokenType::END_OF_FILE, toks[0].type);
        }

        // ===================== ДОПОМІЖНІ ФУНКЦІЇ (для покриття) =====================
        TEST_METHOD(TypeName_MapsCorrectly) {
            Assert::AreEqual(std::string("NUMBER"), typeName(TokenType::NUMBER));
            Assert::AreEqual(std::string("KEYWORD"), typeName(TokenType::KEYWORD));
            Assert::AreEqual(std::string("EOF"), typeName(TokenType::END_OF_FILE));
        }

        TEST_METHOD(Printers_ProduceOutput) {
            std::string src = "let x = 1; // c\n\"s\" 0xAB /*z*/";
            auto toks = Run(src);

            std::stringstream buf;
            std::streambuf* old = std::cout.rdbuf(buf.rdbuf());
            printTokens(toks);
            printColorized(src, toks);
            std::cout.rdbuf(old);

            Assert::IsTrue(buf.str().size() > 0);
        }
    };
}
