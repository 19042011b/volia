#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "volia_ast_json.hpp"
#include "volia_lexer.hpp"

class Parser {
  std::vector<Tok> t;
  size_t i=0;
  struct NodeArena {
    std::vector<Node*> nodes;
    ~NodeArena() { for (Node* node : nodes) delete node; }
  };
  std::shared_ptr<NodeArena> arena = std::make_shared<NodeArena>();
  bool indentation_syntax = false;
  bool parsing_condition = false;
  int condition_parenthesis_depth = 0;
  Tok& cur(){
    return t[i];
  }
  bool at(const std::string&s){
    // Синтаксичний токен має збігатися і за текстом, і за типом.
    // A syntax token must match by both text and token kind.
    if(cur().text!=s)return false;
    return cur().kind==syntax_kind_of(s);
  }
  static std::string syntax_kind_of(const std::string& s){
    static const std::vector<std::string> kws={
      "нехай","якщо","інакше","поки","для","у","функція","повернути",
      "так","істина","ні","хиба","і","або","не","написати",
      "перервати","продовжити","спробувати","зловити","підняти",
      "імпорт","експорт","пропустити","як","клас","поле"};
    if(std::find(kws.begin(),kws.end(),s)!=kws.end())return "KW";
    if(s.size()==1&&std::string("(){}[],:.").find(s[0])!=std::string::npos)return "PUNCT";
    return "OP";
  }
  Tok take(){
    Tok x=cur();
    if(cur().kind!="EOF")i++;
    return x;
  }
  bool accept(const std::string&s){
    if(at(s)){
      take();
      return true;
    }
    return false;
  }
  Tok expect(const std::string&s){
    if(!at(s))throw Err("VOLIA_EXPECTED_TOKEN",
    "Очікувався токен / Expected token "+s,
    cur().start);
    return take();
  }
  Tok expect_kind(const std::string& kind) {
    if (cur().kind != kind) throw Err("VOLIA_EXPECTED_TOKEN", "Очікувався токен / Expected token " + kind,
      cur().start);
    return take();
  }
  Node* n(std::string type,
  Pos a,
  Pos b){
    Node*x=new Node();
    x->type=type;
    x->start=a;
    x->end=b;
    arena->nodes.push_back(x);
    return x;
  }
  void raw(Node*x,
  std::string k,
  std::string v){
    x->raw.push_back({
      k,
      std::move(v)}
    );
  }
  void child(Node*x,
  std::string k,
  Node*v){
    x->children.push_back({
      k,
      v}
    );
  }
  // Декодуємо escape-послідовності під час створення канонічного значення AST.
  // Decode string escapes once when constructing the canonical AST value.
  static std::string decode_string_token(const std::string& token, Pos start) {
    if (token.size() < 2 || (token.front() != '"' && token.front() != 39) ||
        token.back() != token.front()) return token;
    std::string value;
    value.reserve(token.size() - 2);
    for (std::size_t i = 1; i + 1 < token.size(); ++i) {
      char c = token[i];
      if (c != '\\' || i + 2 >= token.size()) {
        value += c;
        continue;
      }
      c = token[++i];
      switch (c) {
        case 'n': value += '\n'; break;
        case 'r': value += '\r'; break;
        case 't': value += '\t'; break;
        case '\\': value += '\\'; break;
        case '"': value += '"'; break;
        case 39: value += static_cast<char>(39); break;
        default:
          throw Err("VOLIA_INVALID_ESCAPE_SEQUENCE",
                    "Невідома escape-послідовність / Unknown escape sequence \\" + std::string(1, c),
                    start);
      }
    }
    return value;
  }
  std::string arr(const std::vector<Node*>&v){
    std::string s="[";
    for(size_t j=0;
    j<v.size();
    j++){
      if(j)s+=",";
      s+=nodejson(v[j]);
    }
    return s+"]";
  }
  void skipnl(){
    while(cur().kind=="NEWLINE")take();
  }
  void lineend(){
    if(cur().kind=="EOF"||cur().kind=="NEWLINE"||at("}")||cur().start.line>t[i-1].end.line)return;
    throw Err("VOLIA_EXPECTED_NEWLINE",
    "Команди потрібно розділяти переносом рядка. / Statements must be separated by a newline.",
    cur().start);
  }
  Node* block(){
    if (indentation_syntax) {
      while (cur().kind == "NEWLINE") take();
      Tok op = expect_kind("INDENT");
      std::vector<Node*> b;
      while (cur().kind != "DEDENT" && cur().kind != "EOF") {
        while (cur().kind == "NEWLINE") take();
        if (cur().kind == "DEDENT" || cur().kind == "EOF") break;
        b.push_back(stmt());
        while (cur().kind == "NEWLINE") take();
      }
      Tok cl = expect_kind("DEDENT");
      Pos start = b.empty() ? op.start : b.front()->start;
      Pos end = b.empty() ? cl.start : b.back()->end;
      Node* x = n("Block", start, end);
      raw(x, "body", arr(b));
      x->statements = b;
      return x;
    }
    Tok op=expect("{");
    std::vector<Node*> b;
    while(!at("}")&&cur().kind!="EOF"){
      while(cur().kind=="NEWLINE")take();
      if(at("}"))break;
      b.push_back(stmt());
      while(cur().kind=="NEWLINE")take();
    }
    Tok cl=expect("}");
    Node*x=n("Block", op.start, cl.end);
    raw(x, "body", arr(b));
    x->statements = b;
    return x;
  }
  int prec(std::string o){
    if(o=="або"||o=="||")return 1;
    if(o=="і"||o=="&&")return 2;
    if(o=="=="||o=="!="||o=="<"||o=="<="||o==">"||o==">=")return 3;
    if(o=="|")return 4;
    if(o=="^")return 5;
    if(o=="&")return 6;
    if(o=="<<"||o==">>")return 7;
    if(o=="+"||o=="-")return 8;
    if(o=="*"||o=="/"||o=="%")return 9;
    if(o=="**")return 11;
    return -1;
  }
  Node* primary(){
    if (parsing_condition && condition_parenthesis_depth == 0 && at("{")) {
      throw Err("VOLIA_AMBIGUOUS_DICTIONARY_CONDITION",
        "Словниковий літерал в умові без круглих дужок неоднозначний; / A dictionary literal in a condition without parentheses is ambiguous; напишіть умову як ({...})",
        cur().start);
    }
    Tok x=take();
    Node*z=nullptr;
    if(x.kind=="NUMBER"){
      z=n("Number",
      x.start,
      x.end);
      raw(z,
      "raw",
      jsonq(decode_string_token(x.text, x.start)));
    }
    else if(x.kind=="STRING"){
      z=n("String",
      x.start,
      x.end);
      raw(z,
      "value",
      jsonq(decode_string_token(x.text, x.start)));
      // Preserve the exact source spelling separately from the decoded value.
      raw(z,
      "raw",
      jsonq(x.text));
    }
    else if(x.kind=="KW"&&(x.text=="так"||x.text=="істина"||x.text=="ні"||x.text=="хиба")){
      z=n("Boolean",
      x.start,
      x.end);
      raw(z,
      "value",
      (x.text=="так"||x.text=="істина")?"true":"false");
    }
    else if(x.kind=="IDENT"){
      z=n("Identifier",
      x.start,
      x.end);
      raw(z,
      "name",
      jsonq(decode_string_token(x.text, x.start)));
    }
    else if(x.kind=="PUNCT"&&x.text=="("){
      if (parsing_condition) ++condition_parenthesis_depth;
      z=expr();
      Tok e=expect(")");
      if (parsing_condition) --condition_parenthesis_depth;
      z->start=x.start;
      z->end=e.end;
    }
    else if(x.kind=="PUNCT"&&x.text=="["){
      std::vector<Node*> a;
      if(!at("]")){
        a.push_back(expr());
        while(accept(","))if(!at("]"))a.push_back(expr());
      }
      Tok e=expect("]");
      z=n("List",
      x.start,
      e.end);
      raw(z,
      "items",
      arr(a));
      z->elements = a;
    }
    else if(x.kind=="PUNCT"&&x.text=="{"){
      std::vector<Node*> a;
      if(!at("}")){
        do{
          Node*k=expr();
          expect(":");
          Node*v=expr();
          Node*entry=n("DictionaryEntry",
          k->start,
          v->end);
          child(entry,
          "key",
          k);
          child(entry,
          "value",
          v);
          a.push_back(entry);
        }
        while(accept(",")&&!at("}"));
      }
      Tok e=expect("}");
      z=n("Dictionary",
      x.start,
      e.end);
      raw(z,
      "entries",
      arr(a));
      z->elements = a;
    }
    else throw Err("VOLIA_EXPECTED_EXPRESSION",
    "Очікувався вираз. / Expected an expression.",
    x.start);
    while(at("(")||at("[")||at(".")){
      if(accept(".")){
        Tok member = take();
        if (member.kind != "IDENT")
          throw Err("VOLIA_EXPECTED_IDENTIFIER",
                    "Після крапки очікувалося ім'я елемента модуля. / Expected a module member name after the dot.",
                    member.start);
        Node* access = n("Member", z->start, member.end);
        child(access, "object", z);
        raw(access, "name", jsonq(decode_string_token(member.text, member.start)));
        z = access;
      }
      else if(accept("(")){
        if (parsing_condition) ++condition_parenthesis_depth;
        std::vector<Node*> args;
        if(!at(")")){
          args.push_back(expr());
          while(accept(","))args.push_back(expr());
        }
        Tok e=expect(")");
        if (parsing_condition) --condition_parenthesis_depth;
        Node*c=n("Call",
        z->start,
        e.end);
        child(c,
        "callee",
        z);
        raw(c,
        "args",
        arr(args));
        c->elements = args;
        z=c;
      }
      else{
        take();
        Node*ix=expr();
        Tok e=expect("]");
        Node*c=n("Index",
        z->start,
        e.end);
        child(c,
        "value",
        z);
        child(c,
        "index",
        ix);
        z=c;
      }
    }
    return z;
  }
  Node* unary(){
    if(at("-")||at("+")||at("!")||at("~")){
      Tok o=take();
      Node*v=expr(6);
      Node*z=n("Unary",
      o.start,
      v->end);
      raw(z,
      "operator",
      jsonq(o.text));
      child(z,
      "operand",
      v);
      return z;
    }
    return primary();
  }
  Node* expr(int min=1){
    Node*l=nullptr;
    if(at("не")&&min<=3){
      Tok o=take();
      Node*v=expr(3);
      l=n("Unary",
      o.start,
      v->end);
      raw(l,
      "operator",
      jsonq(o.text));
      child(l,
      "operand",
      v);
    }
    else l=unary();
    while(true){
      // Бінарний оператор — це токен OP або ключове слово «і»/«або».
      // A binary operator is an OP token or the keyword «і»/«або».
      if(cur().kind=="OP"){}
      else if(cur().kind=="KW"&&(cur().text=="і"||cur().text=="або")){}
      else break;
      int p=prec(cur().text);
      if(p<min)break;
      Tok o=take();
      Node*r=expr(p+(o.text=="**"?0:1));
      Node*z=n("Binary",
      l->start,
      r->end);
      raw(z,
      "operator",
      jsonq(o.text));
      child(z,
      "left",
      l);
      child(z,
      "right",
      r);
      l=z;
    }
    return l;
  }
  Node* stmt(){
    Tok st=cur();
    if (indentation_syntax && at("інакше"))
      throw Err("VOLIA_ELSE_WITHOUT_IF", "`інакше` без відповідного `якщо`. / `інакше` without a matching `якщо`.", st.start);
    if (indentation_syntax && at("зловити"))
      throw Err("VOLIA_CATCH_WITHOUT_TRY", "`зловити` без відповідного `спробувати`. / `зловити` without a matching `спробувати`.", st.start);
    if(accept("поле")){
      Tok nm=take();
      if(nm.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
        "Очікувалося ім'я поля. / Expected a field name.", nm.start);
      expect(":");
      Tok ty=take();
      if(ty.kind!="IDENT")throw Err("VOLIA_EXPECTED_TOKEN",
        "Після ':' очікувалося ім'я типу. / Expected a type name after ':'.", ty.start);
      lineend();
      Node*z=n("Field", st.start, ty.end);
      raw(z, "name", jsonq(nm.text));
      raw(z, "declaredType", jsonq(ty.text));
      return z;
    }
    if(accept("клас")){
      Tok nm=take();
      if(nm.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
        "Очікувалося ім'я класу. / Expected a class name.", nm.start);
      Node*b=block();
      Node*z=n("Class", st.start, b->end);
      raw(z, "name", jsonq(nm.text));
      child(z, "body", b);
      return z;
    }
    if(accept("нехай")){
      Tok name=take();
      if(name.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
      "Очікувалося ім'я змінної. / Expected a variable name.",
      name.start);
      std::string ty="null";
      if(accept(":")){
        Tok q=take();
        if(q.kind!="IDENT")throw Err("VOLIA_EXPECTED_TOKEN",
        "Після ':' очікувалося ім'я типу. / Expected a type name after ':'.",
        q.start);
        ty=jsonq(q.text);
      }
      expect("=");
      Node*v=expr();
      lineend();
      Node*z=n("Let",
      st.start,
      v->end);
      raw(z,
      "name",
      jsonq(name.text));
      raw(z,
      "declaredType",
      ty);
      child(z,
      "value",
      v);
      return z;
    }
    if(accept("написати")){
      expect("(");
      std::vector<Node*> a;
      if(!at(")")){
        a.push_back(expr());
        while(accept(","))a.push_back(expr());
      }
      Tok e=expect(")");
      lineend();
      Node*z=n("Print",
      st.start,
      e.end);
      raw(z,
      "args",
      arr(a));
      z->elements = a;
      return z;
    }
    if(accept("повернути")){
      Node*v=nullptr;
      if(cur().kind!="NEWLINE"&&cur().kind!="EOF"&&!at("}"))v=expr();
      lineend();
      Node*z=n("Return",
      st.start,
      v?v->end:st.end);
      if(v)child(z,
      "value",
      v);
      else raw(z,
      "value",
      "null");
      return z;
    }
    if(accept("підняти")){
      Node*v=expr();
      lineend();
      Node*z=n("Raise",
      st.start,
      v->end);
      child(z,
      "value",
      v);
      return z;
    }
    if(accept("пропустити")){
      lineend();
      return n("Pass",
      st.start,
      st.end);
    }
    if(accept("перервати")||accept("продовжити")){
      bool br=st.text=="перервати";
      lineend();
      return n(br?"Break":"Continue",
      st.start,
      st.end);
    }
    if(accept("імпорт")){
      Tok v=take();
      if(v.kind!="STRING")throw Err("VOLIA_EXPECTED_TOKEN",
      "Шлях імпорту має бути текстовим літералом. / Import path must be a string literal.",
      v.start);
      Node*z=n("Import",
      st.start,
      v.end);
      raw(z,
      "path",
      jsonq(decode_string_token(v.text, v.start)));
      if (accept("як")) {
        Tok alias = take();
        if (alias.kind != "IDENT")
          throw Err("VOLIA_EXPECTED_IDENTIFIER",
                    "Після «як» очікувалося ім'я псевдоніма модуля. / Expected a module alias after «як».",
                    alias.start);
        raw(z, "alias", jsonq(decode_string_token(alias.text, alias.start)));
        z->end = alias.end;
      }
      lineend();
      return z;
    }
    if(accept("якщо")){
      const bool was_parsing_condition = parsing_condition;
      parsing_condition = true;
      condition_parenthesis_depth = 0;
      Node*c=expr();
      parsing_condition = was_parsing_condition;
      Node*y=block();
      skipnl();
      Node*no=nullptr;
      if(accept("інакше")){
        if(at("якщо"))no=stmt();
        else no=block();
      }
      Node*z=n("If",
      st.start,
      no?no->end:y->end);
      child(z,
      "condition",
      c);
      child(z,
      "then",
      y);
      if(no)child(z,
      "otherwise",
      no);
      else raw(z,
      "otherwise",
      "null");
      return z;
    }
    if(accept("поки")){
      const bool was_parsing_condition = parsing_condition;
      parsing_condition = true;
      condition_parenthesis_depth = 0;
      Node*c=expr();
      parsing_condition = was_parsing_condition;
      Node*b=block();
      Node*z=n("While",
      st.start,
      b->end);
      child(z,
      "condition",
      c);
      child(z,
      "body",
      b);
      return z;
    }
    if(accept("для")){
      Tok nm=take();
      if(nm.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
      "Очікувалося ім'я змінної. / Expected a variable name. циклу",
      nm.start);
      expect("у");
      Node*it=expr();
      Node*b=block();
      Node*z=n("IterableFor",
      st.start,
      b->end);
      raw(z,
      "name",
      jsonq(nm.text));
      child(z,
      "iterable",
      it);
      child(z,
      "body",
      b);
      return z;
    }
    if(accept("функція")){
      Tok nm=take();
      if(nm.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
      "Очікувалося ім'я функції. / Expected a function name.",
      nm.start);
      expect("(");
      std::vector<Node*> params;
      if(!at(")")){
        do{
          Tok q=take();
          if(q.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
          "Очікувалося ім'я параметра. / Expected a parameter name.",
          q.start);
          std::string ty="null";
          Pos en=q.end;
          if(accept(":")){
            Tok qt=take();
            if(qt.kind!="IDENT")throw Err("VOLIA_EXPECTED_TOKEN",
            "Після ':' очікувалося ім'я типу. / Expected a type name after ':'.",
            qt.start);
            ty=jsonq(qt.text);
            en=qt.end;
          }
          Node*pn=n("Parameter",
          q.start,
          en);
          raw(pn,
          "name",
          jsonq(q.text));
          raw(pn,
          "declaredType",
          ty);
          params.push_back(pn);
        }
        while(accept(","));
      }
      expect(")");
      std::string ret="null";
      if(accept("->")){
        Tok rt=take();
        if(rt.kind!="IDENT")throw Err("VOLIA_EXPECTED_TOKEN",
        "Після '->' очікувалося ім'я типу. / Expected a return type name after '->'.",
        rt.start);
        ret=jsonq(rt.text);
      }
      Node*b=block();
      Node*z=n("Function",
      st.start,
      b->end);
      raw(z,
      "name",
      jsonq(nm.text));
      std::string ps="[";
      for(size_t j=0;
      j<params.size();
      j++){
        if(j)ps+=",";
        ps+=nodejson(params[j]);
      }
      raw(z,
      "params",
      ps+"]");
      raw(z,
      "declaredReturnType",
      ret);
      z->elements = params;
      raw(z,
      "exported",
      "false");
      child(z,
      "body",
      b);
      return z;
    }
    if(accept("спробувати")){
      Node*a=block();
      skipnl();
      expect("зловити");
      expect("(");
      Tok er=take();
      if(er.kind!="IDENT")throw Err("VOLIA_EXPECTED_IDENTIFIER",
      "Очікувалося ім'я змінної. / Expected a variable name. помилки",
      er.start);
      expect(")");
      Node*h=block();
      Node*z=n("TryCatch",
      st.start,
      h->end);
      raw(z,
      "errorName",
      jsonq(er.text));
      child(z,
      "attempt",
      a);
      child(z,
      "handler",
      h);
      return z;
    }
    if(accept("експорт")){
      if (!at("функція") && !at("нехай"))
        throw Err("VOLIA_EXPORT_DECLARATION_REQUIRED",
                  "Після «експорт» очікується функція або оголошення «нехай». / Expected a function or «нехай» declaration after «експорт».",
                  cur().start);
      Node* declaration = stmt();
      if (declaration->type != "Function" && declaration->type != "Let")
        throw Err("VOLIA_EXPORT_DECLARATION_REQUIRED",
                  "Експортувати можна функцію або змінну. / Only a function or variable can be exported.",
                  st.start);
      for (auto& field : declaration->raw)
        if (field.first == "exported") field.second = "true";
      if (declaration->type == "Let")
        declaration->raw.push_back({"exported", "true"});
      declaration->start = st.start;
      return declaration;
    }
    Node*l=expr();
    if(at("=")||at("+=")||at("-=")||at("*=")||at("/=")||at("%=")||at("**=")){
      Tok op=take();
      Node*v=expr();
      lineend();
      Node*z=n("Assign",
      st.start,
      v->end);
      raw(z,
      "operator",
      jsonq(op.text));
      child(z,
      "target",
      l);
      child(z,
      "value",
      v);
      return z;
    }
    lineend();
    Node*z=n("ExpressionStatement",
    st.start,
    l->end);
    child(z,
    "expression",
    l);
    return z;
  }
  public: explicit Parser(std::vector<Tok>x, bool indent=false):t(std::move(x)),
    indentation_syntax(indent){
  }
  std::shared_ptr<void> ownership() const { return arena; };
  Node* run(){
    std::vector<Node*> b;
    while(cur().kind!="EOF"){
      if(cur().kind=="NEWLINE"){
        take();
        continue;
      }
      b.push_back(stmt());
      while(cur().kind=="NEWLINE")take();
    }
    Node*z=n("Program",
    {
      1,
      1}
    ,
    cur().end);
    raw(z,
    "body",
    arr(b));
    z->statements = b;
    return z;
  }
};
