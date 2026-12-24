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

#include "Interpreter.hpp"

#include "GPTDisplay.hpp"
#include "PortugolErrorStrategy.hpp"
#include "SemanticAnalyzer.hpp"
#include "config.h" // after the ANTLR4 headers, which also define VERSION

#include <sstream>
#include <stdlib.h>

using antlr4::ParserRuleContext;
using antlr4::tree::TerminalNode;

// Only a tree parsed without errors is run, so the position of a child says
// what it is. The generated accessors dynamic_cast the children one by one,
// which was almost half of the instructions of a recursive Portugol function.
template <class T = ParserRuleContext>
static T *ruleAt(ParserRuleContext *ctx, size_t i) {
  return static_cast<T *>(ctx->children[i]);
}

static antlr4::Token *tokenAt(ParserRuleContext *ctx, size_t i) {
  return static_cast<TerminalNode *>(ctx->children[i])->getSymbol();
}

Interpreter::Interpreter(SymbolTable &st, const std::string &host, int port)
    : interpreter(st, host, port), _stable(st), _returning(false) {}

std::string Interpreter::parseLiteral(std::string str) {
  std::string::size_type idx = 0;
  char c;
  while ((idx = str.find('\\', idx)) != std::string::npos) {
    switch (str[idx + 1]) {
    case 'n':
      c = '\n';
      break;
    case 't':
      c = '\t';
      break;
    case 'r':
      c = '\r';
      break;
    case '\\':
      c = '\\';
      break;
    case '\'':
      c = '\'';
      break;
    case '"':
      c = '"';
      break;
    default:
      c = str[idx + 1];
    }
    str.replace(idx, 2, 1, c);
    idx++;
  }
  return str;
}

// Numeric code of a character literal:
//   ''    => 0
//   'a'   => a
//   '\t'  => \t
//   '\n'  => \n
//   '\r'  => \r
//   '\i'  => i
std::string Interpreter::parseChar(std::string str) {
  std::stringstream ret;
  if (str.empty()) {
    return "0";
  }
  if (str[0] == '\\') {
    switch (str[1]) {
    case 't':
      ret << (int)'\t';
      break;
    case 'n':
      ret << (int)'\n';
      break;
    case 'r':
      ret << (int)'\r';
      break;
    default:
      ret << (int)str[1];
    }
    return ret.str();
  } else {
    ret << (int)(signed char)str[0];
    return ret.str();
  }
}

void Interpreter::mapLine(int line, std::string &file, int &localLine) {
  file = GPTDisplay::self()->getCurrentFile();
  GPTDisplay::self()->mapLine(line, file, localLine);
}

void Interpreter::nextCmd(int line) {
  std::string file;
  int localLine;
  mapLine(line, file, localLine);
  interpreter.nextCmd(file, localLine);
}

// Line of the statement's root node in the ANTLR2 AST (T_ATTR, TI_FCALL,
// T_KW_*), which is what the debugger receives.
int Interpreter::stmLine(PortugolParser::StmContext *ctx) {
  ParserRuleContext *s = ruleAt(ctx, 0);
  if (s->getRuleIndex() == PortugolParser::RuleStm_attr) {
    return tokenAt(s, 1)->getLine();
  }
  return ctx->getStart()->getLine();
}

int Interpreter::run(PortugolParser::AlgoritmoContext *tree) {
  int ret = 0;
  if (!tree) {
    return ret;
  }

  _returning = false;
  _functions.clear();
  for (auto f : tree->func_decls()) {
    _functions[f->T_IDENTIFICADOR()->getText()] = f;
  }

  std::string file;
  int localLine;
  mapLine(tree->getStart()->getLine(), file, localLine);
  interpreter.init(file);

  inicio(tree->stm_block());

  if (_returning) {
    ret = interpreter.getReturning();
  }
  return ret;
}

void Interpreter::inicio(PortugolParser::Stm_blockContext *ctx) {
  stmList(ruleAt<PortugolParser::Stm_listContext>(ctx, 1));
  nextCmd(tokenAt(ctx, 2)->getLine());
}

void Interpreter::stm(PortugolParser::StmContext *ctx) {
  nextCmd(stmLine(ctx));

  ParserRuleContext *s = ruleAt(ctx, 0);
  switch (s->getRuleIndex()) {
  case PortugolParser::RuleStm_attr:
    stmAttr(static_cast<PortugolParser::Stm_attrContext *>(s));
    break;
  case PortugolParser::RuleFcall:
    fcall(static_cast<PortugolParser::FcallContext *>(s)); // retToDevNull
    break;
  case PortugolParser::RuleStm_ret:
    stmRet(static_cast<PortugolParser::Stm_retContext *>(s));
    break;
  case PortugolParser::RuleStm_se:
    stmSe(static_cast<PortugolParser::Stm_seContext *>(s));
    break;
  case PortugolParser::RuleStm_enquanto:
    stmEnquanto(static_cast<PortugolParser::Stm_enquantoContext *>(s));
    break;
  case PortugolParser::RuleStm_repita:
    stmRepita(static_cast<PortugolParser::Stm_repitaContext *>(s));
    break;
  case PortugolParser::RuleStm_para:
    stmPara(static_cast<PortugolParser::Stm_paraContext *>(s));
    break;
  }
}

void Interpreter::stmAttr(PortugolParser::Stm_attrContext *ctx) {
  LValue l = lvalue(ruleAt<PortugolParser::LvalueContext>(ctx, 0));
  ExprValue v = expr(ruleAt<PortugolParser::ExprContext>(ctx, 2));
  interpreter.execAttribution(l, v);
}

void Interpreter::stmRet(PortugolParser::Stm_retContext *ctx) {
  ExprValue eval;
  eval.type = TIPO_NULO;
  if (ctx->children.size() > 1) {
    eval = expr(ruleAt<PortugolParser::ExprContext>(ctx, 1));
  }
  interpreter.setReturnExprValue(eval);
  _returning = true;
}

// Runs the statements of a block until a "retorne" is executed, so that
// the interpreter leaves nested blocks and loops like the native and C
// code do.
void Interpreter::stmList(PortugolParser::Stm_listContext *ctx) {
  for (size_t i = 0; i < ctx->children.size() && !_returning; ++i) {
    stm(ruleAt<PortugolParser::StmContext>(ctx, i));
  }
}

// TIPO_ALL is leia(), which reads a lógico in a condition, as in the native
// and C code.
bool Interpreter::condition(PortugolParser::ExprContext *ctx) {
  ExprValue e = expr(ctx);
  if (SemanticAnalyzer::chainEvalType(_stable, ctx) == TIPO_ALL) {
    return Variable::castVal(TIPO_LOGICO, e.value) == "1";
  }
  return e.ifTrue();
}

void Interpreter::stmSe(PortugolParser::Stm_seContext *ctx) {
  bool exec = condition(ruleAt<PortugolParser::ExprContext>(ctx, 1));

  if (exec) {
    stmList(ruleAt<PortugolParser::Stm_listContext>(ctx, 3));
  } else if (ctx->children.size() > 5) { // senao_part
    stmList(ruleAt<PortugolParser::Stm_listContext>(ruleAt(ctx, 4), 1));
  }
}

void Interpreter::stmEnquanto(PortugolParser::Stm_enquantoContext *ctx) {
  PortugolParser::ExprContext *cond = ctx->expr();
  PortugolParser::Stm_listContext *body = ctx->stm_list();

  while (condition(cond)) {
    stmList(body);
    if (_returning) {
      return;
    }
  }
}

void Interpreter::stmRepita(PortugolParser::Stm_repitaContext *ctx) {
  PortugolParser::ExprContext *cond = ctx->expr();
  PortugolParser::Stm_listContext *body = ctx->stm_list();

  do {
    stmList(body);
    if (_returning) {
      return;
    }
  } while (!condition(cond));
}

void Interpreter::stmPara(PortugolParser::Stm_paraContext *ctx) {
  LValue lv = lvalue(ctx->lvalue());
  ExprValue de = expr(ctx->inicio);
  interpreter.execAttribution(lv, de);
  ExprValue ate = expr(ctx->fim);

  int ps = ctx->passo() ? passo(ctx->passo()) : 1;
  PortugolParser::Stm_listContext *body = ctx->stm_list();

  while (true) {
    if (ps > 0) {
      if (!interpreter.execLowerEq(lv, ate))
        break;
    } else {
      if (!interpreter.execBiggerEq(lv, ate))
        break;
    }
    stmList(body);
    if (_returning) {
      return;
    }
    interpreter.execPasso(lv, ps);
  }

  // lv deve ter um valor a mais do que até (ou a menos, se loop decrescente).
  // setar o valor de lv para valor de ate
  interpreter.execAttribution(lv, ate);
}

int Interpreter::passo(PortugolParser::PassoContext *ctx) {
  int p = atoi(ctx->T_INT_LIT()->getText().c_str());
  if (ctx->T_MENOS()) {
    p = -p;
  }
  return p;
}

void Interpreter::funcDecls(PortugolParser::Func_declsContext *ctx,
                            std::list<ExprValue> &args, int line) {
  antlr4::Token *id = tokenAt(ctx, 1);
  std::string name = id->getText();
  std::string file;
  int localLine;
  mapLine(id->getLine(), file, localLine);

  interpreter.beginFunctionCall(file, name, args, line);
  inicio(ruleAt<PortugolParser::Stm_blockContext>(ctx, 7));
  interpreter.endFunctionCall();
}

ExprValue Interpreter::chain(ParserRuleContext *ctx) {
  while (ctx->getRuleIndex() != PortugolParser::RuleExpr_unario &&
         ctx->children.size() == 1) {
    ctx = static_cast<ParserRuleContext *>(ctx->children[0]);
  }
  if (ctx->getRuleIndex() == PortugolParser::RuleExpr_unario) {
    return exprUnario(static_cast<PortugolParser::Expr_unarioContext *>(ctx));
  }
  ExprValue left = chain(static_cast<ParserRuleContext *>(ctx->children[0]));
  for (size_t i = 1; i + 1 < ctx->children.size(); i += 2) {
    antlr4::Token *op =
        static_cast<TerminalNode *>(ctx->children[i])->getSymbol();
    ExprValue right =
        chain(static_cast<ParserRuleContext *>(ctx->children[i + 1]));
    left = binaryOp(op, left, right);
  }
  return left;
}

ExprValue Interpreter::binaryOp(antlr4::Token *op, ExprValue &left,
                                ExprValue &right) {
  switch (op->getType()) {
  case PortugolParser::T_KW_OU:
    return interpreter.evaluateOu(left, right);
  case PortugolParser::T_KW_E:
    return interpreter.evaluateE(left, right);
  case PortugolParser::T_BIT_OU:
    return interpreter.evaluateBitOu(left, right);
  case PortugolParser::T_BIT_XOU:
    return interpreter.evaluateBitXou(left, right);
  case PortugolParser::T_BIT_E:
    return interpreter.evaluateBitE(left, right);
  case PortugolParser::T_IGUAL:
    return interpreter.evaluateIgual(left, right);
  case PortugolParser::T_DIFERENTE:
    return interpreter.evaluateDif(left, right);
  case PortugolParser::T_MAIOR:
    return interpreter.evaluateMaior(left, right);
  case PortugolParser::T_MENOR:
    return interpreter.evaluateMenor(left, right);
  case PortugolParser::T_MAIOR_EQ:
    return interpreter.evaluateMaiorEq(left, right);
  case PortugolParser::T_MENOR_EQ:
    return interpreter.evaluateMenorEq(left, right);
  case PortugolParser::T_MAIS:
    return interpreter.evaluateMais(left, right);
  case PortugolParser::T_MENOS:
    return interpreter.evaluateMenos(left, right);
  case PortugolParser::T_DIV:
    return interpreter.evaluateDiv(
        left, right, GPTDisplay::self()->sourceLine((int)op->getLine()));
  case PortugolParser::T_MULTIP:
    return interpreter.evaluateMultip(left, right);
  case PortugolParser::T_MOD:
    return interpreter.evaluateMod(
        left, right, GPTDisplay::self()->sourceLine((int)op->getLine()));
  default: {
    std::stringstream s;
    s << PACKAGE << ": BUG: operador desconhecido na expressão." << std::endl;
    GPTDisplay::self()->showError(s);
    return left;
  }
  }
}

ExprValue Interpreter::expr(PortugolParser::ExprContext *ctx) {
  return chain(ctx);
}

ExprValue Interpreter::exprUnario(PortugolParser::Expr_unarioContext *ctx) {
  using Element = PortugolParser::Expr_elementoContext;
  if (ctx->children.size() == 1) {
    return element(ruleAt<Element>(ctx, 0));
  }
  ExprValue right = element(ruleAt<Element>(ctx, 1));
  switch (tokenAt(ctx, 0)->getType()) {
  case PortugolParser::T_MENOS:
    return interpreter.evaluateUnNeg(right);
  case PortugolParser::T_MAIS:
    return interpreter.evaluateUnPos(right);
  case PortugolParser::T_KW_NOT:
    return interpreter.evaluateUnNot(right);
  default: // T_BIT_NOT
    return interpreter.evaluateUnBNot(right);
  }
}

ExprValue Interpreter::element(PortugolParser::Expr_elementoContext *ctx) {
  if (ctx->children.size() > 1) { // ( expr )
    return expr(ruleAt<PortugolParser::ExprContext>(ctx, 1));
  }
  ParserRuleContext *e = ruleAt(ctx, 0);
  switch (e->getRuleIndex()) {
  case PortugolParser::RuleLvalue: {
    LValue l = lvalue(static_cast<PortugolParser::LvalueContext *>(e));
    return interpreter.getLValueValue(l);
  }
  case PortugolParser::RuleLiteral:
    return literal(static_cast<PortugolParser::LiteralContext *>(e));
  default:
    return fcall(static_cast<PortugolParser::FcallContext *>(e));
  }
}

ExprValue Interpreter::literal(PortugolParser::LiteralContext *ctx) {
  ExprValue v;
  antlr4::Token *token = tokenAt(ctx, 0);
  switch (token->getType()) {
  case PortugolParser::T_INT_LIT:
    v.setValue(token->getText());
    v.type = TIPO_INTEIRO;
    break;
  case PortugolParser::T_STRING_LIT:
    v.setValue(parseLiteral(unquote(token->getText())));
    v.type = TIPO_LITERAL;
    break;
  case PortugolParser::T_REAL_LIT:
    v.setValue(token->getText());
    v.type = TIPO_REAL;
    break;
  case PortugolParser::T_CARAC_LIT:
    v.setValue(parseChar(unquote(token->getText())));
    v.type = TIPO_CARACTERE;
    break;
  case PortugolParser::T_KW_VERDADEIRO:
    v.setValue("1");
    v.type = TIPO_LOGICO;
    break;
  default: // T_KW_FALSO
    v.setValue("0");
    v.type = TIPO_LOGICO;
  }
  return v;
}

LValue Interpreter::lvalue(PortugolParser::LvalueContext *ctx) {
  LValue l;
  antlr4::Token *id = tokenAt(ctx, 0);
  l.name = id->getText();
  ParserRuleContext *sub = ruleAt(ctx, 1);
  for (size_t i = 1; i < sub->children.size(); i += 3) { // [ expr ]
    ExprValue v = expr(ruleAt<PortugolParser::ExprContext>(sub, i));
    l.addMatrixIndex(v);
    interpreter.checkLValueBounds(
        l, GPTDisplay::self()->sourceLine((int)id->getLine()));
  }
  return l;
}

ExprValue Interpreter::fcall(PortugolParser::FcallContext *ctx) {
  ExprValue v;
  v.type = TIPO_NULO;
  std::list<ExprValue> args;

  ParserRuleContext *fargs = ruleAt(ctx, 2);
  for (size_t i = 0; i < fargs->children.size(); i += 2) { // expr , expr
    args.push_back(expr(ruleAt<PortugolParser::ExprContext>(fargs, i)));
  }

  antlr4::Token *id = tokenAt(ctx, 0);
  std::string name = id->getText();
  if (interpreter.isBuiltInFunction(name)) {
    v = interpreter.execBuiltInFunction(name, args);
  } else {
    std::map<std::string, PortugolParser::Func_declsContext *>::iterator it =
        _functions.find(name);
    if (it == _functions.end()) {
      std::stringstream s;
      s << PACKAGE << ": BUG: função \"" << name << "\" não encontrada."
        << std::endl;
      GPTDisplay::self()->showError(s);
      exit(1);
    }

    std::string file;
    int line;
    mapLine(id->getLine(), file, line);

    funcDecls(it->second, args, line); // executes
    if (!_returning) {
      // retExpr still holds the value of the last retorne run anywhere. A
      // matrix subscript is keyed by its text, so a number must be "0".
      ExprValue zero;
      auto rt = dynamic_cast<PortugolParser::RettypeComTipoContext *>(
          it->second->rettype());
      if (rt && !rt->tp_prim()->T_KW_LITERAL()) {
        zero.value = "0";
      }
      interpreter.setReturnExprValue(zero);
    }
    _returning = false;
    v = interpreter.getReturnExprValue(name);
  }
  return v;
}
