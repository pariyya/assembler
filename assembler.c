#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#define MAX_LINE_LEN 256
#define MAX_LINES 1000
#define TABLE_SIZE 101
#define MAX_LABEL_LEN 10
#define NUM_OPCODES 15

struct Symbol {
    char name[MAX_LABEL_LEN];
    int address;
    int is_defined;
};

struct SymbolTable {
    struct Symbol symbols[TABLE_SIZE];
    int count;
};

struct OpCode {
    char name[10];
    uint32_t opcode;
    int type;
};

struct OpCode opcode_table[] = {
    {"add",  0x0, 0}, {"sub",  0x1, 0}, {"slt",  0x2, 0},
    {"or",   0x3, 0}, {"nand", 0x4, 0}, {"addi", 0x5, 1},
    {"slti", 0x6, 1}, {"ori",  0x7, 1}, {"lui",  0x8, 1},
    {"lw",   0x9, 1}, {"sw",   0xA, 1}, {"beq",  0xB, 1},
    {"jalr", 0xC, 1}, {"j",    0xD, 2}, {"halt", 0xE, 2}
};

unsigned int hash(const char *str) {
    unsigned int hash = 0;
    while (*str) {
        hash = (hash * 31) + (unsigned char)(*str);
        str++;
    }
    return hash % TABLE_SIZE;
}

void init_symbol_table(struct SymbolTable *table) {
    table->count = 0;
    for (int i = 0; i < TABLE_SIZE; i++) {
        table->symbols[i].name[0] = '\0';
        table->symbols[i].address = -1;
        table->symbols[i].is_defined = 0;
    }
}

int add_symbol(struct SymbolTable *table, const char *name, int address) {
    if (strlen(name) >= MAX_LABEL_LEN) {
        fprintf(stderr, "Error: Label '%s' exceeds maximum length\n", name);
        exit(1);
    }

    unsigned int index = hash(name);
    unsigned int start_index = index;

    while (table->symbols[index].is_defined) {
        if (strcmp(table->symbols[index].name, name) == 0) {
            fprintf(stderr, "Error: Duplicate label '%s'\n", name);
            exit(1);
        }
        index = (index + 1) % TABLE_SIZE;
        if (index == start_index) {
            fprintf(stderr, "Error: Symbol table full\n");
            exit(1);
        }
    }

    strcpy(table->symbols[index].name, name);
    table->symbols[index].address = address;
    table->symbols[index].is_defined = 1;
    table->count++;
    return 0;
}

int find_symbol(struct SymbolTable *table, const char *name) {
    unsigned int index = hash(name);
    unsigned int start_index = index;

    while (table->symbols[index].is_defined) {
        if (strcmp(table->symbols[index].name, name) == 0) {
            return table->symbols[index].address;
        }
        index = (index + 1) % TABLE_SIZE;
        if (index == start_index) break;
    }
    return -1;
}

void trim(char *str) {
    char *end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
}

int is_opcode(const char *str) {
    for (size_t i = 0; i < NUM_OPCODES; i++) {
        if (strcmp(opcode_table[i].name, str) == 0) return 1;
    }
    if (strcmp(str, ".fill") == 0 || strcmp(str, ".space") == 0) return 1;
    return 0;
}

int extract_register(const char *str) {
    while (*str == '$' || *str == 'R' || *str == 'r') {
        str++;
    }
    int reg = atoi(str);
    if (reg < 0 || reg > 15) {
        fprintf(stderr, "Error: Invalid register number %d\n", reg);
        exit(1);
    }
    return reg;
}

int parse_line(char *line_input, char *label, char *opcode, char *operands) {
    label[0] = '\0';
    opcode[0] = '\0';
    operands[0] = '\0';

    char line[MAX_LINE_LEN];
    strcpy(line, line_input);

    char *comment = strchr(line, '#');
    if (comment) *comment = '\0';

    line[strcspn(line, "\r\n")] = '\0';

    char *token = strtok(line, " \t");
    if (!token) return 0;

    if (!is_opcode(token)) {
        strcpy(label, token);
        token = strtok(NULL, " \t");
    }

    if (token) {
        strcpy(opcode, token);
        char *rest = strtok(NULL, "");
        if (rest) {
            trim(rest);
            strcpy(operands, rest);
        }
    }

    return 1;
}

void fillSymTab_from_memory(char lines[][MAX_LINE_LEN], int line_count, struct SymbolTable *symT) {
    char label[MAX_LABEL_LEN], opcode[20], operands[MAX_LINE_LEN];
    int address = 0;

    for (int i = 0; i < line_count; i++) {
        if (!parse_line(lines[i], label, opcode, operands)) continue;

        if (label[0] != '\0') {
            if (!isalpha((unsigned char)label[0])) {
                fprintf(stderr, "Error: Label '%s' must start with a letter\n", label);
                exit(1);
            }
            add_symbol(symT, label, address);
        }

        if (opcode[0] == '\0') continue;

        if (strcmp(opcode, ".fill") == 0) {
            address++;
        } else if (strcmp(opcode, ".space") == 0) {
            int n = atoi(operands);
            if (n <= 0) {
                fprintf(stderr, "Error: Invalid space count\n");
                exit(1);
            }
            address += n;
        } else {
            address++;
        }
    }
}

uint32_t assemble_instruction(char *opcode, char *operands, struct SymbolTable *symT, int current_pc) {
    if (strcmp(opcode, ".fill") == 0) {
        if (isalpha((unsigned char)operands[0])) {
            int addr = find_symbol(symT, operands);
            if (addr == -1) {
                fprintf(stderr, "Error: Undefined label '%s'\n", operands);
                exit(1);
            }
            return (uint32_t)addr;
        }
        return (uint32_t)atoi(operands);
    }

    int op_idx = -1;
    for (size_t i = 0; i < NUM_OPCODES; i++) {
        if (strcmp(opcode_table[i].name, opcode) == 0) {
            op_idx = (int)i;
            break;
        }
    }

    if (op_idx == -1) {
        fprintf(stderr, "Error: Undefined opcode '%s'\n", opcode);
        exit(1);
    }

    struct OpCode op = opcode_table[op_idx];
    uint32_t machine_code = 0;
    uint32_t opcode_bits = (op.opcode & 0xF) << 24;

    char *tokens[3];
    int count = 0;
    if (operands[0] != '\0') {
        char *tok = strtok(operands, ",");
        while (tok && count < 3) {
            trim(tok);
            tokens[count++] = tok;
            tok = strtok(NULL, ",");
        }
    }

    if (op.type == 0) {
        if (count != 3) { fprintf(stderr, "Error: R-type needs 3 operands\n"); exit(1); }
        uint32_t rd = extract_register(tokens[0]);
        uint32_t rs = extract_register(tokens[1]);
        uint32_t rt = extract_register(tokens[2]);
        machine_code = opcode_bits | (rs << 20) | (rt << 16) | (rd << 12);

    } else if (op.type == 1) {
        uint32_t rs = 0, rt = 0;
        int32_t offset = 0;

        if (strcmp(opcode, "lui") == 0) {
            if (count != 2) { fprintf(stderr, "Error: lui needs 2 operands\n"); exit(1); }
            rt = extract_register(tokens[0]);
            offset = atoi(tokens[1]);
        } else if (strcmp(opcode, "jalr") == 0) {
            if (count != 2) { fprintf(stderr, "Error: jalr needs 2 operands\n"); exit(1); }
            rt = extract_register(tokens[0]);
            rs = extract_register(tokens[1]);
        } else if (strcmp(opcode, "beq") == 0) {
            if (count != 3) { fprintf(stderr, "Error: beq needs 3 operands\n"); exit(1); }
            rs = extract_register(tokens[0]);
            rt = extract_register(tokens[1]);
            if (isalpha((unsigned char)tokens[2][0])) {
                int target = find_symbol(symT, tokens[2]);
                if (target == -1) { fprintf(stderr, "Error: Undefined label '%s'\n", tokens[2]); exit(1); }
                offset = target - current_pc - 1;
            } else {
                offset = atoi(tokens[2]);
            }
        } else {
            if (count != 3) { fprintf(stderr, "Error: I-type needs 3 operands\n"); exit(1); }
            rt = extract_register(tokens[0]);
            rs = extract_register(tokens[1]);
            if (isalpha((unsigned char)tokens[2][0])) {
                int target = find_symbol(symT, tokens[2]);
                if (target == -1) { fprintf(stderr, "Error: Undefined label '%s'\n", tokens[2]); exit(1); }
                offset = target;
            } else {
                offset = atoi(tokens[2]);
            }
        }

        if (offset < -32768 || offset > 32767) {
            fprintf(stderr, "Error: Offset %d out of range\n", offset);
            exit(1);
        }

        uint32_t u_offset = (uint32_t)(offset & 0xFFFF);
        machine_code = opcode_bits | (rs << 20) | (rt << 16) | u_offset;

    } else if (op.type == 2) {
        if (strcmp(opcode, "halt") == 0) {
            machine_code = opcode_bits;
        } else if (strcmp(opcode, "j") == 0) {
            if (count != 1) { fprintf(stderr, "Error: j needs 1 operand\n"); exit(1); }
            uint32_t target = 0;
            if (isalpha((unsigned char)tokens[0][0])) {
                int addr = find_symbol(symT, tokens[0]);
                if (addr == -1) { fprintf(stderr, "Error: Undefined label '%s'\n", tokens[0]); exit(1); }
                target = (uint32_t)addr;
            } else {
                target = (uint32_t)atoi(tokens[0]);
            }
            machine_code = opcode_bits | (target & 0xFFFF);
        }
    }

    return machine_code;
}

void second_pass_to_console(char lines[][MAX_LINE_LEN], int line_count, struct SymbolTable *symT) {
    char label[MAX_LABEL_LEN], opcode[20], operands[MAX_LINE_LEN];
    int address = 0;

    printf("\n================ Machine Code Output ================\n");
    for (int i = 0; i < line_count; i++) {
        if (!parse_line(lines[i], label, opcode, operands)) continue;
        if (opcode[0] == '\0') continue;

        if (strcmp(opcode, ".space") == 0) {
            int n = atoi(operands);
            for (int k = 0; k < n; k++) printf("0\n");
            address += n;
        } else {
            uint32_t code = assemble_instruction(opcode, operands, symT, address);
            printf("%d\n", (int32_t)code);
            address++;
        }
    }
    printf("=====================================================\n");
}

int main() {
    char lines[MAX_LINES][MAX_LINE_LEN];
    int line_count = 0;

    printf("Enter Assembly Code (Press Enter on an empty line to finish):\n");
    printf("-----------------------------------------------------------\n");

    while (line_count < MAX_LINES) {
        if (!fgets(lines[line_count], MAX_LINE_LEN, stdin)) break;
        if (lines[line_count][0] == '\n' || lines[line_count][0] == '\r') break;
        line_count++;
    }

    if (line_count == 0) {
        fprintf(stderr, "Error: No code provided\n");
        return 1;
    }

    struct SymbolTable symTable;
    init_symbol_table(&symTable);

    fillSymTab_from_memory(lines, line_count, &symTable);
    second_pass_to_console(lines, line_count, &symTable);

    return 0;
}