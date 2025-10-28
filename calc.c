// code written by Murad Hashimov ID:241ADB148
// my github repository: (optional) https://github.com/OuOOI00/C_lab1
// how to run:
// gcc -O2 -Wall -Wextra -std=c17 -o calc calc.c 
// ./calc input.txt

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <sys/stat.h>
#include <dirent.h>     // POSIX directory scan
#ifdef _WIN32
  #include <direct.h>   // _mkdir
#endif

#define STUDENT_ID "241ADB148"     


// These global variables keep track of errors and positions while parsing.
// They are used across multiple parsing functions to maintain state.
static size_t errorPos = 0;        // position of the first detected error
static size_t lastNumPos = 0;      // start position of the last parsed number
static size_t lastPrimPos = 0;     // start position of the last primary - a number or bracketed expression
static int lineStart = 1;          // true if we are currently at the beginning of a line


static double my_fabs(double x)
{
    if (x < 0.0) {
        return -x;
    }
    return x;
}
static long long my_llround(double x)
{
    if (x >= 0.0) {
        return (long long)(x + 0.5);
    }
    return (long long)(x - 0.5);
}

// This function checks if a floating-point number is effectively zero.
static int isZero(double num) { return my_fabs(num) < 1e-15; }

// This function checks if a floating-point number is almost an integer.
// We use this to decide whether to print results as integers or as floats.
static int isWhole(double num) { return fabs(num - my_llround(num)) < 1e-12; }

// This sets the error position only once to avoid overwriting the first error found.
// It ensures that even if multiple errors occur, only the first one is reported.
static void setError(size_t pos) {
    if (errorPos == 0) errorPos = pos ? pos : 1;
}

// This function skips over whitespace and full-line comments that start with '#'
// so that the parser always looks at meaningful parts of the expression.
// Skip whitespace and treat '#' as a comment from here to end-of-line (anywhere).
static void skipSpacesAndComments(const char* text, size_t len, size_t* indeex) {
    for (;;) {
        // skip spaces/tabs/CR
        while (*indeex < len) {
            char c = text[*indeex];
            if (c == ' ' || c == '\t' || c == '\r') { (*indeex)++; }
            else break;
        }

        // handle newline: consume and mark start of line
        if (*indeex < len && text[*indeex] == '\n') {
            (*indeex)++;
            lineStart = 1;
            continue;
        }

        // if we see a '#', skip to end of this line 
        if (*indeex < len && text[*indeex] == '#') {
            while (*indeex < len && text[*indeex] != '\n') (*indeex)++;
            if (*indeex < len && text[*indeex] == '\n') { (*indeex)++; }
            lineStart = 1;
            continue; 
        }

        lineStart = 0;
        return;
    }
}


// Forward declaration for recursive call
static double parseExpression(const char* text, size_t len, size_t* indeex, int stopAtParen);

// This function parses a number (integer or floating-point) from the input string.
// If it fails to read any digits, it reports an error.
static double parseNumber(const char* text, size_t len, size_t* indeex) {
    skipSpacesAndComments(text, len, indeex);
    size_t start = *indeex;
    char* endPtr = NULL;
    double val = strtod(text + *indeex, &endPtr);

    // If no characters were consumed, it's not a valid number
    if (endPtr == text + *indeex) {
        setError(start + 1);
        return 0.0;
    }

    lastNumPos = start + 1; // record where this number started
    *indeex += (size_t)(endPtr - (text + *indeex)); // move index past the number
    return val;
}

// This function handles parsing of either a number or a parenthesized subexpression.
// For example, it can parse "3", "(2+3)", or nested forms like "((1+2)*3)".
static double parsePrimary(const char* text, size_t len, size_t* indeex) {
    skipSpacesAndComments(text, len, indeex);
    if (*indeex >= len) { setError(len + 1); return 0.0; }

    // If we find '(', we must parse everything inside as a sub-expression
    if (text[*indeex] == '(') {
        lastPrimPos = (*indeex) + 1;
        (*indeex)++;
        double val = parseExpression(text, len, indeex, 1); // Recursive call
        if (errorPos) return 0.0;

        skipSpacesAndComments(text, len, indeex);
        if (*indeex >= len || text[*indeex] != ')') {
            // Missing a closing parenthesis → report position of error
            if (lastNumPos) setError(lastNumPos);
            else setError((*indeex < len) ? (*indeex + 1) : (len + 1));  
            return 0.0;
        }
        (*indeex)++; // Skip the closing parenthesis
        return val;
    }

    // Otherwise, parse a number directly
    double val = parseNumber(text, len, indeex);
    if (errorPos) return 0.0;
    lastPrimPos = lastNumPos;
    return val;
}

// This function handles multiplication (*) and division (/) in the expression.
// It ensures correct order of operations before addition and subtraction.
static double parseTerm(const char* text, size_t len, size_t* indeex) {

    // Parse the first primary (number or parenthesis expression)
    double result = parsePrimary(text, len, indeex);
    if (errorPos) return 0.0;   // Stop if an error already occurred

    for (;;) {
        // Skip any spaces or comments before checking the next operator
        skipSpacesAndComments(text, len, indeex);
        if (*indeex >= len) break;   // End of text reached

        char op = text[*indeex];     // Read the operator
        if (op != '*' && op != '/') break;  // Stop if it's not * or /

        size_t opPos1 = (*indeex) + 1;  // Save position of the operator (for error reporting)
        (*indeex)++;                    // Move past the operator

        // Save position just after '/' or '*' to report divide-by-zero correctly
        size_t divisorSpanStart1 = (*indeex) + 1;

        // Check that something valid (a number or '(') follows the operator
        size_t probe = *indeex;
        skipSpacesAndComments(text, len, &probe);
        if (probe >= len || text[probe] == ')' ||
            text[probe] == '+' || text[probe] == '-' ||
            text[probe] == '*' || text[probe] == '/') {
            setError(opPos1);  // Error if no valid right-hand side
            return 0.0;
        }

        // Parse the right-hand side number or expression
        double right = parsePrimary(text, len, indeex);
        if (errorPos) return 0.0;  // Stop if parsing failed

        if (op == '*') {
            // Normal multiplication
            result *= right;
        } else {
            // Division, but check for zero to avoid invalid math
            if (isZero(right)) { 
                setError(divisorSpanStart1); // Report where divisor started
                return 0.0;
            }
            result /= right;
        }
    }

    return result; // Return the evaluated result for this term
}



// This function handles addition (+) and subtraction (-).
// It also controls when to stop parsing if we reach a closing parenthesis.
static double parseExpression(const char* text, size_t len, size_t* indeex, int stopAtParen) {
    double result = parseTerm(text, len, indeex);
    if (errorPos) return 0.0;

    for (;;) {
        skipSpacesAndComments(text, len, indeex);
        if (*indeex >= len) break;

        if (text[*indeex] == ')') {
            if (stopAtParen) break;
            setError((*indeex) + 1);
            return 0.0;
        }

        char op = text[*indeex];
        if (op != '+' && op != '-') {
            setError((*indeex) + 1);
            return 0.0;
        }

        size_t opPos1 = (*indeex) + 1;          
        (*indeex)++;                            

        
        size_t probe = *indeex;
        skipSpacesAndComments(text, len, &probe);
        if (probe >= len || text[probe] == ')' ||
            text[probe] == '+' || text[probe] == '-' ||
            text[probe] == '*' || text[probe] == '/') {
            setError(opPos1);
            return 0.0;
        }

        double right = parseTerm(text, len, indeex);
        if (errorPos) return 0.0;

        if (op == '+') result += right; else result -= right;
    }
    return result;
}


// This function evaluates one complete expression line.
// It ensures there are no leftover characters after the expression ends.
static double evalLine(const char* text, size_t len) {
    size_t i = 0;
    double val = parseExpression(text, len, &i, 0);
    if (errorPos) return 0.0;
    skipSpacesAndComments(text, len, &i);
    if (i < len) setError(i + 1); // detect extra invalid characters
    return val;
}

// This function finds where one line ends and where the next line starts.
// It works with both Unix (\n) and Windows (\r\n) line endings.
static void findLine(const char* text, size_t len, size_t start, size_t* end, size_t* next) {
    size_t i = start;
    while (i < len && text[i] != '\n' && text[i] != '\r') i++;
    *end = i;
    if (i < len) {
        if (text[i] == '\r' && i + 1 < len && text[i + 1] == '\n') *next = i + 2;
        else *next = i + 1;
    } else *next = i;
}

// The main function handles reading the input file, checking limits,
// parsing each line, and printing either the result or an error message.
int main(int argc, char** arggs) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s input.txt\n", arggs[0]);
        return 1;
    }

    FILE* file = fopen(arggs[1], "rb");
    if (!file) { perror("Error opening file"); return 1; }

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    if (fileSize < 0) { perror("ftell"); fclose(file); return 1; }


    // Allocate enough memory for the entire file plus a null terminator.
    fseek(file, 0, SEEK_SET);
    char* buffer = (char*)malloc((size_t)fileSize + 1);
    if (!buffer) { fprintf(stderr, "Out of memory\n"); fclose(file); return 1; }

    size_t bytesRead = fread(buffer, 1, (size_t)fileSize, file);
    fclose(file);
    buffer[bytesRead] = '\0';

    // Process the file line by line
    size_t pos = 0;
    while (pos < bytesRead) {
        size_t lineEnd, nextLine;
        findLine(buffer, bytesRead, pos, &lineEnd, &nextLine);

        const char* line = buffer + pos;
        size_t lineLen = lineEnd - pos;

        // Skip blank and comment lines
        size_t t = 0;
        while (t < lineLen && (line[t] == ' ' || line[t] == '\t' || line[t] == '\r')) t++;
        if (t < lineLen && line[t] == '#') { pos = nextLine; continue; }
        if (t >= lineLen) { pos = nextLine; continue; }

        // Reset all trackers before evaluating the next expression
        errorPos = 0;
        lastNumPos = 0;
        lastPrimPos = 0;
        lineStart = 1;

        // Evaluate this expression line
        double result = evalLine(line, lineLen);

        // Print either a result or an error with its position
        if (errorPos) {
            size_t globalPos = pos + errorPos;
            printf("ERROR:%zu\n", globalPos);
        } else {
            if (isWhole(result)) printf("%lld\n", (long long)my_llround(result));
            else printf("%.15g\n", result);
        }

        pos = nextLine; // Move to the start of the next line
    }

    // Free allocated memory and end the program
    free(buffer);
    return 0;
}
