/*
 *   Copyright (C) 2003-2006 by Thiago Silva                               *
 *   thiago.silva@kdemal.net                                               *
 *   Copyright (C) 2026 by Marcelo Jorge Vieira                            *
 *   metal@alucinados.com                                                  *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 */

#include "Portugol2CTranslator.hpp"
#include "GPTDisplay.hpp"
#include "PortugolErrorStrategy.hpp"
#include "SemanticAnalyzer.hpp"

#include <cstdlib>
#include <iostream>

using namespace std;
using antlr4::ParserRuleContext;
using antlr4::tree::TerminalNode;

// C reserves file-scope names that begin with "_", so a bare "_" prefix can
// turn a program identifier into a keyword (_Bool), a predefined macro
// (__LINE__) or a crt symbol (_start). Functions get a prefix of their own
// because a local or parameter may share a function's name.
static string varName(const string &id) { return "v_" + id; }
static string funcName(const string &id) { return "f_" + id; }
static string matrixParamName(const string &id) { return "p_" + id; }

Portugol2CTranslator::Portugol2CTranslator(SymbolTable &st)
    : _stable(st), _currentScopeType(-1),
      _currentScope(SymbolTable::GlobalScope), _indexTemps(0), _valueTemps(0) {}

void Portugol2CTranslator::indent() { _indent += "   "; }

void Portugol2CTranslator::unindent() {
  _indent = _indent.substr(0, _indent.length() - 3);
}

void Portugol2CTranslator::init(const string &name) {
  stringstream s;
  s << "/* algoritmo " << name << " */\n\n";
  s << "#define _GNU_SOURCE\n"; // nescessario para evitar gcc:warning em
                                // getline()
  s << "#include <math.h>\n";
  s << "#include <stdio.h>\n";
  s << "#include <string.h>\n";
  s << "#include <stdarg.h>\n";
  s << "#include <stdlib.h>\n\n";
  s << "typedef short int boolean;\n";
  s << "#ifndef TRUE\n";
  s << " #define TRUE 1\n";
  s << "#endif\n";
  s << "#ifndef FALSE\n";
  s << " #define FALSE 0\n";
  s << "#endif\n\n";
  s << "int idx = 0;\n"
       "char** allocated = NULL;\n"
       "void collect(char* str) {\n"
       "  allocated = (char**) realloc((void*)allocated, "
       "sizeof(char**)*(idx+1));\n"
       "  if(!allocated) {\n"
       "    fprintf(stderr, \"Erro ao alocar memória. Abordando...\\n\");\n"
       "  }\n"
       "  allocated[idx++] = str;\n"
       "}\n";
  s << "void cleanup() {\n"
       "  int i;\n"
       "  for(i = 0; i < idx; i++) {\n"
       "    free(allocated[i]);\n"
       "  }\n"
       "  free(allocated);\n"
       "}\n\n";
  s << "void matrix_cpy(void *src, void* dest, int type, int size) {\n"
       "   int i;\n"
       "   int *ds,*dd;\n"
       "   double *fs,*fd;\n"
       "   char *cs,*cd;\n"
       "   char **css,**cdd;\n"
       "   boolean *bs,*bd;\n"
       "   switch(type) {\n"
       "     case 'i':\n"
       "       ds = (int*) src;\n"
       "       dd = (int*) dest;\n"
       "       for(i = 0; i < size; i++) dd[i] = ds[i];\n"
       "       break;\n"
       "     case 'f':\n"
       "       fs = (double*) src;\n"
       "       fd = (double*) dest;\n"
       "       for(i = 0; i < size; i++) fd[i] = fs[i];\n"
       "       break;\n"
       "     case 'c':\n"
       "       cs = (char*) src;\n"
       "       cd = (char*) dest;\n"
       "       for(i = 0; i < size; i++) cd[i] = cs[i];\n"
       "       break;\n"
       "     case 's':\n"
       "       css = (char**) src;\n"
       "       cdd = (char**) dest;\n"
       "       for(i = 0; i < size; i++) cdd[i] = css[i];\n"
       "       break;\n"
       "     case 'b':\n"
       "       bs = (boolean*) src;\n"
       "       bd = (boolean*) dest;\n"
       "       for(i = 0; i < size; i++) bd[i] = bs[i];\n"
       "       break;\n"
       "     default:\n"
       "       fprintf(stderr, \"bug: tipo nao suportado: %c\\n\", type);\n"
       "       exit(1);\n"
       "   }\n"
       "}\n";
  s << "void matrix_init(void *matrix, int type, int size) {\n"
       "   int i;\n"
       "   int *d;\n"
       "   double* f;\n"
       "   char* c;\n"
       "   char** s;\n"
       "   boolean* b;\n"
       "   switch(type) {\n"
       "     case 'i':\n"
       "       d = (int*) matrix;\n"
       "       for(i = 0; i < size; i++) d[i] = 0;\n"
       "       break;\n"
       "     case 'f':\n"
       "       f = (double*) matrix;\n"
       "       for(i = 0; i < size; i++) f[i] = 0;\n"
       "       break;\n"
       "     case 'c':\n"
       "       c = (char*) matrix;\n"
       "       for(i = 0; i < size; i++) c[i] = 0;\n"
       "       break;\n"
       "     case 's':\n"
       "       s = (char**) matrix;\n"
       "       for(i = 0; i < size; i++) s[i] = 0;\n"
       "       break;\n"
       "     case 'b':\n"
       "       b = (boolean*) matrix;\n"
       "       for(i = 0; i < size; i++) b[i] = 0;\n"
       "       break;\n"
       "     default:\n"
       "       fprintf(stderr, \"bug: tipo nao suportado: %c\\n\", type);\n"
       "       exit(1);\n"
       "   }\n"
       "}\n";
  s << "int check_index(int idx, int size, int line, const char* name) {\n"
       "   if(idx < 0 || idx >= size) {\n"
       "     fprintf(stderr, \"gpt: Erro de execução próximo a linha %d"
       " - Overflow em \\\"%s[%d]\\\". Abortando...\\n\", line, name, idx);\n"
       "     exit(1);\n"
       "   }\n"
       "   return idx;\n"
       "}\n";
  s << "void divisao_por_zero(int line) {\n"
       "   fprintf(stderr, \"gpt: Erro de execução próximo a linha %d"
       " - Divisão por 0 é ilegal. Abortando...\\n\", line);\n"
       "   exit(1);\n"
       "}\n";
  s << "int div_inteiro(int a, int b, int line) {\n"
       "   if(b == 0) {\n"
       "     divisao_por_zero(line);\n"
       "   }\n"
       "   if(b == -1) {\n"
       "     return (int)(0u - (unsigned)a);\n"
       "   }\n"
       "   return a / b;\n"
       "}\n";
  s << "double div_real(double a, double b, int line) {\n"
       "   if(b == 0) {\n"
       "     divisao_por_zero(line);\n"
       "   }\n"
       "   return a / b;\n"
       "}\n";
  s << "int mod_inteiro(int a, int b, int line) {\n"
       "   if(b == 0) {\n"
       "     divisao_por_zero(line);\n"
       "   }\n"
       "   if(b == -1) {\n"
       "     return 0;\n"
       "   }\n"
       "   return a % b;\n"
       "}\n";
  s << "void imprima(char* format, ...) {\n"
       "   va_list args;\n"
       "   va_start(args, format);\n"
       "   int d;\n"
       "   double f;\n"
       "   int c;\n"
       "   char* s;\n"
       "   int b;\n"
       "   while(*format) {\n"
       "     switch(*format) {\n"
       "       case 'd':\n"
       "         d = va_arg(args, int);\n"
       "         printf(\"%d\", d); \n"
       "         break;\n"
       "       case 'f':\n"
       "         f = va_arg(args, double);\n"
       "         if(isnan(f)) {\n"
       "           printf(\"nan\");\n"
       "         } else {\n"
       "           printf(\"%.2f\", f);\n"
       "         }\n"
       "         break;\n"
       "       case 'c':\n"
       "         c = va_arg(args, int);\n"
       "         printf(\"%c\", c);\n"
       "         break;\n"
       "       case 's':\n"
       "         s = va_arg(args, char*);\n"
       "         if(!s) {\n"
       "           printf(\"(nulo)\");\n"
       "         } else {\n"
       "           printf(\"%s\", s);\n"
       "         }\n"
       "         break;\n"
       "       case 'b':\n"
       "         b = va_arg(args, int);\n"
       "         if(b) {\n"
       "           printf(\"verdadeiro\");\n"
       "         } else {\n"
       "           printf(\"falso\");\n"
       "         }\n"
       "         break;\n"
       "       default:\n"
       "         fprintf(stderr, \"bug: modificador nao suportado: %c\\n\", "
       "*format);\n"
       "         exit(1);\n"
       "     }\n"
       "     format++;\n"
       "   }\n"
       "   va_end(args);\n"
       "   printf(\"\\n\");\n"
       "}\n\n";
  s << "char* leia_linha() {\n"
       "   static char *linha = NULL;\n"
       "   static size_t len = 0;\n"
       "   ssize_t read;\n"
       "   read = getline(&linha, &len, stdin);\n"
       "   if(read == -1) {\n"
       "     return \"\";\n"
       "   }\n"
       "   if(read > 0 && linha[read-1] == '\\n') {\n"
       "     linha[read-1] = 0;\n"
       "   }\n"
       "   return linha;\n"
       "}\n";
  s << "int leia_inteiro() {\n"
       "   return atoi(leia_linha());\n"
       "}\n";
  s << "signed char leia_caractere() {\n"
       "   return leia_linha()[0];\n"
       "}\n";
  s << "double leia_real() {\n"
       "   return atof(leia_linha());\n"
       "}\n";
  s << "char* leia_literal() {\n"
       "   char *lit = NULL;\n"
       "   size_t  len = 0;\n"
       "   ssize_t read;\n"
       "   read = getline(&lit, &len, stdin);\n"
       "   if(read == -1 || (read == 1 && lit[0] == '\\n')) {\n"
       "     free(lit);\n"
       "     return NULL;\n"
       "   }\n"
       "   if(lit[read-1] == '\\n') {\n"
       "     lit[read-1] = 0;\n"
       "   }\n"
       "   collect(lit);\n"
       "   return lit;\n"
       "}\n";
  s << "boolean leia_logico() {\n"
       "   char* logico;\n"
       "   logico = leia_linha();\n"
       "   if(logico[0] == 0) {\n"
       "      return FALSE;\n"
       "   }\n"
       "   if(strcmp(\"falso\",logico) == 0) {\n"
       "      return FALSE;\n"
       "   } else if(strcmp(\"0\",logico) == 0) {\n"
       "      return FALSE;\n"
       "   }\n"
       "   return TRUE;\n"
       "}\n";
  s << "int str_strlen(char* str) {\n"
       "   if(str == 0) {\n"
       "     return 0;\n"
       "   }\n"
       "   return strlen(str);\n"
       "}\n";
  s << "boolean str_comp(char* left, char* right) {\n"
       "   if (!left && !right) {\n"
       "      return TRUE;\n"
       "   }\n"
       "   if (!left || !right) {\n"
       "      return FALSE;\n"
       "   }\n"
       "   if(str_strlen(left) != str_strlen(right)) {\n"
       "     return FALSE;\n"
       "   }\n"
       "   if((str_strlen(left)==0) && (str_strlen(right)==0)) {\n"
       "     return TRUE;\n"
       "   }\n"
       "   return (strcmp(left, right)==0);\n"
       "}\n";
  s << "char* return_literal(char* str) {\n"
       "  char* lit = NULL;\n"
       "  if(!str) {\n"
       "    return NULL;\n"
       "  }\n"
       "  lit = (char*) malloc(sizeof(char)*(str_strlen(str)+1));\n"
       "  strcpy(lit, str);\n"
       "  collect(lit);\n"
       "  return lit;\n"
       "}\n\n";

  _head << s.str();

  _currentScope = SymbolTable::GlobalScope;
}

void Portugol2CTranslator::setScope(const string &scope) {
  _currentScope = scope;
}

void Portugol2CTranslator::addPrototype(const string &str) {
  _head << str << endl;
}

void Portugol2CTranslator::writeln(const string &str, bool doIndent) {
  if (doIndent)
    _txt << _indent;
  _txt << str << endl;
}

void Portugol2CTranslator::write(const string &str, bool doIndent) {
  if (doIndent)
    _txt << _indent;
  _txt << str;
}

void Portugol2CTranslator::writeInitStms() {
  _txt << _scope_init_stms.str();
  _scope_init_stms.str("");
}

void Portugol2CTranslator::addInitStm(const string &s) {
  _scope_init_stms << "   " << s << "\n";
}

string Portugol2CTranslator::nextIndexTemp() {
  stringstream s;
  s << "gpt_idx" << _indexTemps++;
  return s.str();
}

void Portugol2CTranslator::writeChecks(const list<string> &checks) {
  for (list<string>::const_iterator it = checks.begin(); it != checks.end();
       ++it) {
    writeln(*it);
  }
}

// int also holds caractere and lógico values: an expression of those types
// can be wider than char or boolean in C, and the temporary must not change
// the value the expression had in place.
string Portugol2CTranslator::nextValueTemp(int type) {
  stringstream s;
  s << "gpt_val" << _valueTemps++;
  string ctype = "int";
  if (type == TIPO_REAL) {
    ctype = "double";
  } else if (type == TIPO_LITERAL || type == TIPO_ALL) {
    ctype = "char*";
  }
  _valueTempDecls.push_back(ctype + " " + s.str() + ";");
  return s.str();
}

// The body of a C function is written to a _txt of its own, so that the
// temporaries it needs can be declared before it once it is complete.
void Portugol2CTranslator::beginBody(stringstream &outer) { outer.swap(_txt); }

void Portugol2CTranslator::endBody(stringstream &outer) {
  string body = _txt.str();
  _txt.swap(outer);
  for (const string &d : _valueTempDecls) {
    _txt << "   " << d << "\n";
  }
  _valueTempDecls.clear();
  _txt << body;
}

// C leaves unspecified the order in which it evaluates operands and
// arguments (GCC evaluates arguments right to left), while the interpreter
// and the native code go left to right. When an operand calls a function,
// every operand whose evaluation it can see or change, except the last,
// goes first into a temporary through the comma operator; with all, the
// last one too. Returns the assignments to put before the expression.
string Portugol2CTranslator::sequence(const vector<Production *> &operands,
                                      bool all) {
  bool calls = false;
  int unstable = 0;
  size_t last = 0;
  for (size_t i = 0; i < operands.size(); ++i) {
    calls = calls || operands[i]->calls;
    if (!operands[i]->stable()) {
      ++unstable;
      last = i;
    }
  }
  if (!all && (!calls || unstable < 2)) {
    return "";
  }

  string prefix;
  for (size_t i = 0; i < operands.size(); ++i) {
    Production *p = operands[i];
    if (p->stable() || (i == last && !all)) {
      continue;
    }
    string temp = nextValueTemp(p->first);
    prefix += temp + " = " + p->second + ", ";
    p->second = temp;
  }
  return prefix;
}

// The type of the leia_* function translateFunctionName picks.
static int leiaType(int expected) {
  switch (expected) {
  case TIPO_REAL:
  case TIPO_CARACTERE:
  case TIPO_LOGICO:
    return expected;
  case TIPO_LITERAL:
  case TIPO_ALL:
    return TIPO_LITERAL;
  default:
    return TIPO_INTEIRO;
  }
}

string Portugol2CTranslator::translateFunctionName(const string &id, int type) {
  Symbol s = _stable.getSymbol(SymbolTable::GlobalScope, id);
  if (s.isBuiltin) {
    if (s.lexeme == "leia") {
      switch (type) {
      case TIPO_REAL:
        return "leia_real";
      case TIPO_LITERAL:
      case TIPO_ALL:
        return "leia_literal";
      case TIPO_CARACTERE:
        return "leia_caractere";
      case TIPO_LOGICO:
        return "leia_logico";
      case TIPO_INTEIRO:
      default:
        return "leia_inteiro";
      }
    } else { // imprima
      return id;
    }
  } else {
    return funcName(id);
  }
}

string Portugol2CTranslator::translateFunctionParams(const string &id,
                                                     list<Production> &params) {
  Symbol s = _stable.getSymbol(SymbolTable::GlobalScope, id);

  if (s.isBuiltin && (id == "imprima")) {
    stringstream first_arg;
    first_arg << "\"";
    for (list<Production>::iterator it = params.begin(); it != params.end();
         ++it) {
      switch ((*it).first) {
      case TIPO_INTEIRO:
        first_arg << "d";
        break;
      case TIPO_REAL:
        first_arg << "f";
        break;
      case TIPO_CARACTERE:
        first_arg << "c";
        break;
      case TIPO_LITERAL:
      case TIPO_ALL:
        first_arg << "s";
        break;
      case TIPO_LOGICO:
        first_arg << "b";
        break;
      }
    }
    first_arg << "\"";
    params.push_front(Production(TIPO_LITERAL, first_arg.str()));
  }

  stringstream ret;
  string v;
  for (list<Production>::iterator it = params.begin(); it != params.end();
       ++it) {
    ret << v << (*it).second;
    v = ", ";
  }
  return ret.str();
}

string Portugol2CTranslator::translateType(int type) {
  string str;
  switch (type) {
  case TIPO_NULO:
    str = "void";
    break;
  case TIPO_INTEIRO:
    str = "int";
    break;
  case TIPO_REAL:
    str = "double";
    break;
  case TIPO_CARACTERE:
    str = "signed char";
    break;
  case TIPO_LITERAL:
    str = "char*";
    break;
  case TIPO_LOGICO:
    str = "boolean";
    break;
  default:
    cerr << "Erro interno: tipo nao suportado (pt2c::translateType)." << endl;
    exit(1);
  }
  return str;
}

string Portugol2CTranslator::translateBinExpr(const Production &left,
                                              const Production &right,
                                              size_t optoken) {
  stringstream ret;
  if ((left.first != TIPO_LITERAL) && (right.first != TIPO_LITERAL)) {
    switch (optoken) {
    case PortugolParser::T_IGUAL:
      ret << left.second << "==" << right.second;
      break;
    case PortugolParser::T_DIFERENTE:
      ret << left.second << "!=" << right.second;
      break;
    case PortugolParser::T_MAIOR:
      ret << left.second << ">" << right.second;
      break;
    case PortugolParser::T_MENOR:
      ret << left.second << "<" << right.second;
      break;
    case PortugolParser::T_MAIOR_EQ:
      ret << left.second << ">=" << right.second;
      break;
    case PortugolParser::T_MENOR_EQ:
      ret << left.second << "<=" << right.second;
      break;
    default:
      cerr << "Erro interno: op nao suportado (pt2c::translateBinExpr)."
           << endl;
      exit(1);
    }
    return ret.str();
  }

  switch (optoken) {
  case PortugolParser::T_IGUAL:
    ret << "str_comp(" << left.second << "," << right.second << ")";
    break;
  case PortugolParser::T_DIFERENTE:
    ret << "!str_comp(" << left.second << "," << right.second << ")";
    break;
  case PortugolParser::T_MAIOR:
    ret << "(str_strlen(" << left.second << ") > str_strlen(" << right.second
        << "))";
    break;
  case PortugolParser::T_MENOR:
    ret << "(str_strlen(" << left.second << ") < str_strlen(" << right.second
        << "))";
    break;
  case PortugolParser::T_MAIOR_EQ:
    ret << "(str_strlen(" << left.second << ") >= str_strlen(" << right.second
        << "))";
    break;
  case PortugolParser::T_MENOR_EQ:
    ret << "(str_strlen(" << left.second << ") <= str_strlen(" << right.second
        << "))";
    break;
  default:
    cerr << "Erro interno: op nao suportado (pt2c::translateBinExpr)." << endl;
    exit(1);
  }
  return ret.str();
}

char Portugol2CTranslator::matrixTypeChar(int type) {
  switch (type) {
  case TIPO_INTEIRO:
    return 'i';
  case TIPO_REAL:
    return 'f';
  case TIPO_CARACTERE:
    return 'c';
  case TIPO_LITERAL:
    return 's';
  case TIPO_LOGICO:
    return 'b';
  }
  return 0;
}

// Type of an intermediate result inside a flat expression chain, following
// SemanticEval::evaluateExpr (the analyzer only annotates whole nodes).
int Portugol2CTranslator::binaryType(int left, int right, size_t optoken) {
  switch (optoken) {
  case PortugolParser::T_IGUAL:
  case PortugolParser::T_DIFERENTE:
  case PortugolParser::T_MAIOR:
  case PortugolParser::T_MENOR:
  case PortugolParser::T_MAIOR_EQ:
  case PortugolParser::T_MENOR_EQ:
  case PortugolParser::T_KW_OU:
  case PortugolParser::T_KW_E:
    return TIPO_LOGICO;
  default:
    break;
  }
  if (left == TIPO_REAL || right == TIPO_REAL)
    return TIPO_REAL;
  if (left == TIPO_INTEIRO || right == TIPO_INTEIRO)
    return TIPO_INTEIRO;
  if (left == TIPO_CARACTERE || right == TIPO_CARACTERE)
    return TIPO_CARACTERE;
  if (left == TIPO_LOGICO || right == TIPO_LOGICO)
    return TIPO_LOGICO;
  return TIPO_NULO;
}

string Portugol2CTranslator::translate(PortugolParser::AlgoritmoContext *tree) {
  _head.str("");
  _txt.str("");
  _scope_init_stms.str("");
  _indent = "";
  _currentScopeType = -1;
  _indexTemps = 0;
  _valueTemps = 0;
  _valueTempDecls.clear();

  init(tree->declaracao_algoritmo()->T_IDENTIFICADOR()->getText());

  if (tree->var_decl_block()) {
    variaveis(tree->var_decl_block()->var_decl());
  }

  principal(tree->stm_block());

  for (auto f : tree->func_decls()) {
    funcDecls(f);
  }

  return _head.str() + _txt.str();
}

void Portugol2CTranslator::variaveis(
    const vector<PortugolParser::Var_declContext *> &decls) {
  stringstream str;
  stringstream init;

  for (auto decl : decls) {
    int type = SemanticAnalyzer::tipoDecl(decl->tipo_decl());
    list<int> dims = SemanticAnalyzer::dimensoes(decl->tipo_decl());

    if (dims.empty()) { // primitivo
      for (auto id : decl->T_IDENTIFICADOR()) {
        str << translateType(type) << " " << varName(id->getText()) << " = 0;";
        writeln(str.str());
        str.str("");
      }
    } else { // matriz
      for (auto id : decl->T_IDENTIFICADOR()) {
        str << translateType(type) << " " << varName(id->getText());
        for (int dim : dims) {
          str << "[" << dim << "]";
        }
        str << ";";
        writeln(str.str());

        init << "matrix_init(" << varName(id->getText()) << ", ";
        init << "'" << matrixTypeChar(type) << "', ";

        int tsize = 1;
        for (int dim : dims) {
          tsize = tsize * dim;
        }
        init << tsize << ");";
        addInitStm(init.str());
        init.str("");
        str.str("");
      }
    }
  }
}

void Portugol2CTranslator::principal(PortugolParser::Stm_blockContext *ctx) {
  writeln("\nint main(void) {");
  indent();
  stringstream outer;
  beginBody(outer);

  stmBlock(ctx);

  writeln("cleanup();");
  writeln("return EXIT_SUCCESS;\n}");
  unindent();
  endBody(outer);
}

void Portugol2CTranslator::stmBlock(PortugolParser::Stm_blockContext *ctx) {
  writeInitStms();
  stmList(ctx->stm_list());
}

void Portugol2CTranslator::stmList(PortugolParser::Stm_listContext *ctx) {
  for (auto s : ctx->stm()) {
    stm(s);
  }
}

void Portugol2CTranslator::stm(PortugolParser::StmContext *ctx) {
  if (auto s = dynamic_cast<PortugolParser::StmAtribuicaoContext *>(ctx)) {
    stmAttr(s->stm_attr());
  } else if (auto s =
                 dynamic_cast<PortugolParser::StmChamadaFuncContext *>(ctx)) {
    Production fc = fcall(s->fcall(), TIPO_ALL);
    writeln(fc.second + ";");
  } else if (auto s = dynamic_cast<PortugolParser::StmRetornoContext *>(ctx)) {
    stmRet(s->stm_ret());
  } else if (auto s =
                 dynamic_cast<PortugolParser::StmCondicionalContext *>(ctx)) {
    stmSe(s->stm_se());
  } else if (auto s = dynamic_cast<PortugolParser::StmEnquantoContext *>(ctx)) {
    stmEnquanto(s->stm_enquanto());
  } else if (auto s = dynamic_cast<PortugolParser::StmRepitaContext *>(ctx)) {
    stmRepita(s->stm_repita());
  } else if (auto s = dynamic_cast<PortugolParser::StmParaContext *>(ctx)) {
    stmPara(s->stm_para());
  }
}

void Portugol2CTranslator::stmAttr(PortugolParser::Stm_attrContext *ctx) {
  LValue lv = lvalue(ctx->lvalue(), true);
  Production e = expr(ctx->expr(), lv.value.first);

  stringstream str;
  str << lv.value.second << " = " << convertTo(lv.value.first, e).second << ";";
  if (lv.checks.empty()) {
    writeln(str.str());
  } else {
    writeln("{");
    indent();
    writeChecks(lv.checks);
    writeln(str.str());
    unindent();
    writeln("}");
  }
}

// With hoist the subscripts are checked by statements left in checks, which
// the caller emits before the statement that uses the lvalue, so an
// out-of-range subscript aborts before the right-hand side runs, as in the
// interpreter and the native binary.
Portugol2CTranslator::LValue
Portugol2CTranslator::lvalue(PortugolParser::LvalueContext *ctx, bool hoist) {
  LValue lv;
  stringstream s;

  antlr4::Token *id = ctx->T_IDENTIFICADOR()->getSymbol();
  Symbol symb = _stable.getSymbol(_currentScope, id->getText(), true);
  lv.value.first = symb.type.primitiveType();
  list<int> dims = symb.type.dimensions();
  list<int>::iterator dim = dims.begin();
  s << varName(id->getText());
  // A whole matrix is passed by address and cannot wait in a temporary.
  bool wholeMatrix = !dims.empty() && ctx->array_sub()->expr().empty();
  lv.value.reads = symb.scope == SymbolTable::GlobalScope && !wholeMatrix;

  string prefix;
  if (ctx->array_sub()) {
    int line = GPTDisplay::self()->sourceLine((int)id->getLine());
    vector<Production> subs;
    for (auto e : ctx->array_sub()->expr()) {
      Production sub = expr(e, TIPO_INTEIRO);
      stringstream check;
      check << "check_index(" << sub.second << ", " << *dim << ", " << line
            << ", \"" << id->getText() << "\")";
      sub.first = TIPO_INTEIRO;
      sub.second = check.str();
      sub.traps = true;
      subs.push_back(sub);
      ++dim;
    }
    if (hoist) {
      for (const Production &sub : subs) {
        string temp = nextIndexTemp();
        lv.checks.push_back("int " + temp + " = " + sub.second + ";");
        s << "[" << temp << "]";
      }
    } else {
      vector<Production *> operands;
      for (Production &sub : subs) {
        operands.push_back(&sub);
        lv.value.merge(sub);
      }
      prefix = sequence(operands, false);
      for (const Production &sub : subs) {
        s << "[" << sub.second << "]";
      }
    }
  }

  lv.value.second = s.str();
  if (!prefix.empty()) {
    lv.value.second = "(" + prefix + lv.value.second + ")";
  }
  return lv;
}

Portugol2CTranslator::Production
Portugol2CTranslator::fcall(PortugolParser::FcallContext *ctx, int expct_type) {
  Production p;
  list<Production> lp;
  int count = 0;

  string id = ctx->T_IDENTIFICADOR()->getText();
  p.second = translateFunctionName(id, expct_type);
  Symbol f = _stable.getSymbol(SymbolTable::GlobalScope, id); // so we get
                                                              // the params
  p.first = f.type.primitiveType();
  int type = f.param.paramType(count++);

  if (f.isBuiltin && id == "leia") {
    p.first = leiaType(expct_type);
  }
  p.calls = true;

  vector<Production *> args;
  if (ctx->fargs()) {
    for (auto e : ctx->fargs()->expr()) {
      lp.push_back(convertTo(type, expr(e, type)));
      args.push_back(&lp.back());
      p.merge(lp.back());
      type = f.param.paramType(count++);
    }
  }
  string prefix = sequence(args, false);

  p.second += "(";
  p.second += translateFunctionParams(id, lp);
  p.second += ")";
  if (!prefix.empty()) {
    p.second = "(" + prefix + p.second + ")";
  }
  return p;
}

void Portugol2CTranslator::stmRet(PortugolParser::Stm_retContext *ctx) {
  int expecting_type = TIPO_NULO;
  bool isGlobalEscope = _currentScope == SymbolTable::GlobalScope;
  if (isGlobalEscope) {
    expecting_type = TIPO_INTEIRO; // o retorno no bloco principal é do
                                   // TIPO_INTEIRO
  } else {
    expecting_type =
        _stable.getSymbol(SymbolTable::GlobalScope, _currentScope, true)
            .type.primitiveType();
  }

  Production e;
  if (auto r = dynamic_cast<PortugolParser::RetorneComExprContext *>(ctx)) {
    e = convertTo(expecting_type, expr(r->expr(), expecting_type));
  }

  stringstream str;
  str << "return ";
  if (_currentScopeType == TIPO_LITERAL) {
    str << "return_literal(" << e.second << ")";
  } else {
    str << e.second;
  }
  str << ";";
  writeln(str.str());
}

void Portugol2CTranslator::stmSe(PortugolParser::Stm_seContext *ctx) {
  Production e = expr(ctx->expr(), TIPO_LOGICO);

  stringstream str;
  str << "if(" << e.second << ") {";
  writeln(str.str());
  indent();

  stmList(ctx->stm_list());

  unindent();
  write("}");

  if (ctx->senao_part()) {
    writeln(" else {", false);
    indent();

    stmList(ctx->senao_part()->stm_list());

    unindent();
    writeln("}");
  }
  writeln("");
}

void Portugol2CTranslator::stmEnquanto(
    PortugolParser::Stm_enquantoContext *ctx) {
  Production e = expr(ctx->expr(), TIPO_LOGICO);

  stringstream str;
  str << "while(" << e.second << ") {";
  writeln(str.str());
  indent();

  stmList(ctx->stm_list());

  unindent();
  writeln("}");
}

void Portugol2CTranslator::stmRepita(PortugolParser::Stm_repitaContext *ctx) {
  stringstream str;
  str << "do{";
  writeln(str.str());
  indent();

  stmList(ctx->stm_list());

  Production e = expr(ctx->expr(), TIPO_LOGICO);

  unindent();
  str.str("");
  str << "}while (! " << e.second << ");";
  writeln(str.str());
}

void Portugol2CTranslator::stmPara(PortugolParser::Stm_paraContext *ctx) {
  LValue lv = lvalue(ctx->lvalue(), true);
  Production var = lv.value;
  Production de = expr(ctx->inicio, TIPO_INTEIRO);
  Production ate = expr(ctx->fim, TIPO_INTEIRO);

  bool haspasso = false;
  bool crescente = true;
  string passo;
  if (ctx->passo()) {
    haspasso = true;
    if (ctx->passo()->T_MENOS()) {
      crescente = false; // decrescente
    }
    passo = ctx->passo()->T_INT_LIT()->getText();
  }

  stringstream limit;
  limit << "gpt_ate" << _indexTemps++;

  writeln("{");
  indent();
  writeChecks(lv.checks);
  writeln(var.second + " = " + de.second + ";");
  writeln("int " + limit.str() + " = " + ate.second + ";");
  stringstream str;
  if (!haspasso) {
    str << "for(;" << var.second << "<=" << limit.str() << ";" << var.second
        << "+=" << 1 << ") {";
  } else {
    if (crescente) {
      str << "for(;" << var.second << "<=" << limit.str() << ";" << var.second
          << "+=" << passo << ") {";
    } else {
      str << "for(;" << var.second << ">=" << limit.str() << ";" << var.second
          << "-=" << passo << ") {";
    }
  }
  writeln(str.str());
  indent();

  stmList(ctx->stm_list());

  unindent();
  writeln("}");
  writeln(var.second + " = " + limit.str() + ";");
  unindent();
  writeln("}");
}

// A number given to a lógico is verdadeiro when it is not zero, as in the
// interpreter and the native code; C would truncate a real stored in an int.
Portugol2CTranslator::Production
Portugol2CTranslator::convertTo(int type, const Production &e) {
  if ((type == TIPO_LOGICO) &&
      ((e.first == TIPO_REAL) || (e.first == TIPO_INTEIRO) ||
       (e.first == TIPO_CARACTERE))) {
    Production p = e;
    p.first = TIPO_LOGICO;
    p.second = "(" + e.second + " != 0)";
    return p;
  }
  return e;
}

Portugol2CTranslator::Production
Portugol2CTranslator::combine(Production left, Production right,
                              antlr4::Token *op) {
  Production p;
  size_t optoken = op->getType();
  p.first = binaryType(left.first, right.first, optoken);
  p.merge(left);
  p.merge(right);
  p.traps = p.traps || optoken == PortugolParser::T_DIV ||
            optoken == PortugolParser::T_MOD;

  // The interpreter evaluates both sides of "e" and "ou", where C's && and
  // || would skip the right one.
  string prefix;
  if (optoken == PortugolParser::T_KW_OU || optoken == PortugolParser::T_KW_E) {
    if (right.calls || right.traps) {
      prefix = sequence({&left, &right}, true);
    }
  } else {
    prefix = sequence({&left, &right}, false);
  }

  stringstream call;
  switch (optoken) {
  case PortugolParser::T_KW_OU:
    p.second = "(" + left.second + "||" + right.second + ")";
    break;
  case PortugolParser::T_KW_E:
    p.second = "(" + left.second + "&&" + right.second + ")";
    break;
  case PortugolParser::T_BIT_OU:
    p.second = "(" + left.second + "|" + right.second + ")";
    break;
  case PortugolParser::T_BIT_XOU:
    p.second = "(" + left.second + "^" + right.second + ")";
    break;
  case PortugolParser::T_BIT_E:
    p.second = "(" + left.second + "&" + right.second + ")";
    break;
  case PortugolParser::T_IGUAL:
  case PortugolParser::T_DIFERENTE:
  case PortugolParser::T_MAIOR:
  case PortugolParser::T_MENOR:
  case PortugolParser::T_MAIOR_EQ:
  case PortugolParser::T_MENOR_EQ:
    p.second = "(" + translateBinExpr(left, right, optoken) + ")";
    break;
  case PortugolParser::T_MAIS:
    p.second = "(" + left.second + "+" + right.second + ")";
    break;
  case PortugolParser::T_MENOS:
    p.second = "(" + left.second + "-" + right.second + ")";
    break;
  case PortugolParser::T_DIV:
    call << (p.first == TIPO_REAL ? "div_real(" : "div_inteiro(") << left.second
         << ", " << right.second << ", "
         << GPTDisplay::self()->sourceLine((int)op->getLine()) << ")";
    p.second = call.str();
    break;
  case PortugolParser::T_MULTIP:
    p.second = "(" + left.second + "*" + right.second + ")";
    break;
  case PortugolParser::T_MOD:
    call << "mod_inteiro(" << left.second << ", " << right.second << ", "
         << GPTDisplay::self()->sourceLine((int)op->getLine()) << ")";
    p.second = call.str();
    break;
  default:
    cerr << "Erro interno: op nao suportado (pt2c::combine)." << endl;
    exit(1);
  }
  if (!prefix.empty()) {
    p.second = "(" + prefix + p.second + ")";
  }
  return p;
}

// Folds a flat "operand (op operand)*" chain left to right, like the
// left-associative nested nodes of the ANTLR2 AST. The type of the whole
// chain comes from the SemanticAnalyzer annotation, as the walker read it
// from PortugolAST::getEvalType().
template <typename Ctx, typename Fn>
Portugol2CTranslator::Production
Portugol2CTranslator::binaryChain(Ctx *ctx, int expct_type, Fn operand) {
  const vector<antlr4::tree::ParseTree *> &children = ctx->children;
  Production left =
      operand(static_cast<ParserRuleContext *>(children[0]), expct_type);
  if (children.size() == 1) {
    return left;
  }
  for (size_t i = 1; i + 1 < children.size(); i += 2) {
    antlr4::Token *op = static_cast<TerminalNode *>(children[i])->getSymbol();
    Production right =
        operand(static_cast<ParserRuleContext *>(children[i + 1]), expct_type);
    left = combine(left, right, op);
  }
  left.first = _stable.getEvalType(ctx);
  return left;
}

Portugol2CTranslator::Production
Portugol2CTranslator::expr(PortugolParser::ExprContext *ctx, int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprE(static_cast<PortugolParser::Expr_eContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprE(PortugolParser::Expr_eContext *ctx,
                            int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprBitOu(static_cast<PortugolParser::Expr_bit_ouContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprBitOu(PortugolParser::Expr_bit_ouContext *ctx,
                                int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprBitXou(static_cast<PortugolParser::Expr_bit_xouContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprBitXou(PortugolParser::Expr_bit_xouContext *ctx,
                                 int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprBitE(static_cast<PortugolParser::Expr_bit_eContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprBitE(PortugolParser::Expr_bit_eContext *ctx,
                               int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprIgual(static_cast<PortugolParser::Expr_igualContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprIgual(PortugolParser::Expr_igualContext *ctx,
                                int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprRelacional(
        static_cast<PortugolParser::Expr_relacionalContext *>(c), t);
  });
}

Portugol2CTranslator::Production Portugol2CTranslator::exprRelacional(
    PortugolParser::Expr_relacionalContext *ctx, int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprAd(static_cast<PortugolParser::Expr_adContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprAd(PortugolParser::Expr_adContext *ctx,
                             int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprMultip(static_cast<PortugolParser::Expr_multipContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprMultip(PortugolParser::Expr_multipContext *ctx,
                                 int expct_type) {
  return binaryChain(ctx, expct_type, [this](ParserRuleContext *c, int t) {
    return exprUnario(static_cast<PortugolParser::Expr_unarioContext *>(c), t);
  });
}

Portugol2CTranslator::Production
Portugol2CTranslator::exprUnario(PortugolParser::Expr_unarioContext *ctx,
                                 int expct_type) {
  Production p;
  Production right;

  if (auto u = dynamic_cast<PortugolParser::ExprElementoContext *>(ctx)) {
    p = element(u->expr_elemento(), expct_type);
  } else if (auto u =
                 dynamic_cast<PortugolParser::ExprNegativaContext *>(ctx)) {
    right = element(u->expr_elemento(), expct_type);
    p.second = "(-";
    p.second += right.second + ")";
    p.first = _stable.getEvalType(ctx);
    p.merge(right);
  } else if (auto u =
                 dynamic_cast<PortugolParser::ExprPositivaContext *>(ctx)) {
    right = element(u->expr_elemento(), expct_type);
    p.second = "(+";
    p.second += right.second + ")";
    p.first = _stable.getEvalType(ctx);
    p.merge(right);
  } else if (auto u = dynamic_cast<PortugolParser::ExprNotContext *>(ctx)) {
    right = element(u->expr_elemento(), expct_type);
    p.second = "(!";
    p.second += right.second + ")";
    p.first = _stable.getEvalType(ctx);
    p.merge(right);
  } else if (auto u = dynamic_cast<PortugolParser::ExprBitNotContext *>(ctx)) {
    right = element(u->expr_elemento(), expct_type);
    p.second = "(~";
    p.second += right.second + ")";
    p.first = _stable.getEvalType(ctx);
    p.merge(right);
  }
  return p;
}

Portugol2CTranslator::Production
Portugol2CTranslator::element(PortugolParser::Expr_elementoContext *ctx,
                              int expct_type) {
  Production p;
  if (auto e = dynamic_cast<PortugolParser::ElemLvalueContext *>(ctx)) {
    p = lvalue(e->lvalue(), false).value;
  } else if (auto e = dynamic_cast<PortugolParser::ElemLiteralContext *>(ctx)) {
    p = literal(e->literal());
  } else if (auto e = dynamic_cast<PortugolParser::ElemFcallContext *>(ctx)) {
    p = fcall(e->fcall(), expct_type);
  } else if (auto e =
                 dynamic_cast<PortugolParser::ElemParentesesContext *>(ctx)) {
    p = expr(e->expr(), expct_type);
  }
  return p;
}

// Trigraphs are replaced before escapes are read, even inside literals,
// under -std=c11 or -trigraphs: "??/" would become a backslash.
static string escapeQuestionMarks(const string &text) {
  string ret;
  for (string::size_type i = 0; i < text.size(); ++i) {
    if (text[i] == '\\' && i + 1 < text.size()) {
      ret += text[i++];
      ret += text[i];
    } else if (text[i] == '?') {
      ret += "\\?";
    } else {
      ret += text[i];
    }
  }
  return ret;
}

Portugol2CTranslator::Production
Portugol2CTranslator::literal(PortugolParser::LiteralContext *ctx) {
  Production p;
  if (auto i = dynamic_cast<PortugolParser::LitInteiroContext *>(ctx)) {
    p.first = TIPO_INTEIRO;
    p.second = i->T_INT_LIT()->getText();
  } else if (auto s = dynamic_cast<PortugolParser::LitStringContext *>(ctx)) {
    string text = unquote(s->T_STRING_LIT()->getText());
    p.first = TIPO_LITERAL;
    if (text.length() == 0) {
      p.second = "0";
    } else {
      p.second = "\"";
      p.second += escapeQuestionMarks(text);
      p.second += "\"";
    }
  } else if (auto r = dynamic_cast<PortugolParser::LitRealContext *>(ctx)) {
    p.first = TIPO_REAL;
    p.second = r->T_REAL_LIT()->getText();
  } else if (auto c =
                 dynamic_cast<PortugolParser::LitCaractereContext *>(ctx)) {
    string text = unquote(c->T_CARAC_LIT()->getText());
    p.first = TIPO_CARACTERE;
    if (text.length() > 0 && (signed char)text[0] < 0) {
      // Its UTF-8 bytes between quotes are a multi-character constant in C.
      p.second = "(" + to_string((int)(signed char)text[0]) + ")";
    } else if (text.length() > 0) {
      p.second = "'";
      p.second += escapeQuestionMarks(text);
      p.second += "'";
    } else {
      p.second = "0";
    }
  } else if (dynamic_cast<PortugolParser::LitVerdadeiroContext *>(ctx)) {
    p.first = TIPO_LOGICO;
    p.second = "TRUE";
  } else if (dynamic_cast<PortugolParser::LitFalsoContext *>(ctx)) {
    p.first = TIPO_LOGICO;
    p.second = "FALSE";
  }
  return p;
}

void Portugol2CTranslator::funcDecls(PortugolParser::Func_declsContext *ctx) {
  stringstream str;
  stringstream cpy;
  stringstream decl;
  string comma;

  string id = ctx->T_IDENTIFICADOR()->getText();
  setScope(id);
  // nota: nao estamos usando a producao "rettype" para saber o tipo de
  //       retorno. Procuramos diretamente na tabela de simbolos.
  //       (conveniencia)
  _currentScopeType = _stable.getSymbol(SymbolTable::GlobalScope, id, true)
                          .type.primitiveType();
  str << translateType(_currentScopeType);
  str << " " << funcName(id) << "(";

  if (ctx->fparams()) {
    for (auto param : ctx->fparams()->fparam()) {
      int type = SemanticAnalyzer::tipoDecl(param->tipo_decl());
      list<int> dims = SemanticAnalyzer::dimensoes(param->tipo_decl());
      string pid = param->T_IDENTIFICADOR()->getText();

      if (dims.empty()) { // primitivo
        str << comma << translateType(type) << " " << varName(pid);
        comma = ", ";
      } else { // matriz
        stringstream s;
        s << comma << translateType(type) << " " << matrixParamName(pid);
        decl << translateType(type) << " " << varName(pid);

        comma = ",";
        for (int dim : dims) {
          s << "[" << dim << "]";
          decl << "[" << dim << "]";
        }

        decl << ";";
        addInitStm(decl.str());
        decl.str("");

        cpy << "matrix_cpy(" << matrixParamName(pid) << ", " << varName(pid)
            << ", ";
        cpy << "'" << matrixTypeChar(type) << "', ";

        int tsize = 1;
        for (int dim : dims) {
          tsize = tsize * dim;
        }
        cpy << tsize << ");";
        addInitStm(cpy.str());
        cpy.str("");
        str << s.str();
      }
    }
  }

  str << ")";
  stringstream prototype;
  prototype << str.str() << ";";
  addPrototype(prototype.str());

  str << " {";
  writeln(str.str());
  indent();
  stringstream outer;
  beginBody(outer);

  if (auto vars = dynamic_cast<PortugolParser::FvarDeclComVarsContext *>(
          ctx->fvar_decl())) {
    variaveis(vars->var_decl());
  }

  stmBlock(ctx->stm_block());

  if (_currentScopeType != TIPO_NULO) {
    writeln("return 0;");
  }

  unindent();
  writeln("}");
  endBody(outer);
  setScope(SymbolTable::GlobalScope);
  _currentScopeType = -1;
}
