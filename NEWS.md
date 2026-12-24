# NEWS

Notícias e destaques das versões do **GPT (GPortugol)**.

Este arquivo apresenta um resumo das principais mudanças de cada versão, com
foco em funcionalidades e correções relevantes para os usuários.

## 2.0.0 - 2026-12-24

- `gpt -o` gera executáveis de 64 bits: ELF64 x86-64 no GNU/Linux e PE32+
  no Windows. Os reais do executável nativo passam a ter precisão dupla e,
  abaixo de 2^63 em valor absoluto, saem iguais aos da tradução para C, e
  qualquer NASM 2.x monta o código.
- O interpretador guarda os reais com todos os dígitos e os converte e
  imprime como a tradução para C.
- Novo backend AArch64 para GNU/Linux, que gera executáveis com o `as` e o
  `ld` do binutils, e nova opção `-a` para escolher entre `x86-64` e
  `arm64`. Cada release traz também um pacote para Linux aarch64.
- O `gpt` compila no macOS em arm64 (Apple Silicon), e lá `gpt -o` gera
  executáveis Mach-O com o `cc` do Xcode Command Line Tools. O CI passa a
  testar nesse sistema, e cada release traz também um pacote para macOS
  arm64, que roda a partir do macOS 11 sem o Homebrew.
- Num GNU/Linux i386 sobre kernel de 64 bits, como o i386 do Debian 13,
  `gpt -o` gera executável x86-64.
- O lexer e o parser passam a ser gerados pelo ANTLR 4, que substitui o
  ANTLR 2.7.7 no build, e strings aceitam qualquer caractere UTF-8.
- O `de` e o `até` de um `para` são calculados uma vez, na entrada do laço,
  nos três modos.
- A função `arredonda` da biblioteca padrão passa a devolver o valor
  arredondado.
- Um NaN sai como `nan` nos três modos, em qualquer processador.
- Um número convertido para lógico é `verdadeiro` quando é diferente de
  zero, em qualquer contexto e nos três modos.
- Programas que cada modo executava de um jeito diferente passam a ser
  recusados na compilação: escapes além de `\n`, `\r`, `\t`, `\\`, `\"`,
  `\'` e `\?`, uma chamada de função sem tipo de retorno ou uma matriz sem
  subscritos onde se espera um valor, e uma matriz de outro tipo de
  elemento como argumento.
- A tradução para C avalia chamadas e operandos da esquerda para a direita,
  e `e` e `ou` avaliam os dois lados, como nos outros modos.
- Matrizes com dimensão negativa ou com mais de 67108864 elementos e
  programas com mais de 100 níveis de aninhamento são recusados, em vez de
  corromper a memória do executável ou derrubar o `gpt`.
- O executável nativo não para mais em 1 MiB de literais: a memória cresce
  enquanto o sistema a fornecer.
- Uma função com tipo que termina sem `retorne` devolve o valor zero do tipo
  nos três modos, e o interpretador converte argumentos e valores de retorno
  para o tipo declarado.
- Um lógico lido de uma linha vazia ou do fim da entrada vale `falso` nos
  três modos, e o executável nativo lê reais com expoente, `inf` e `nan`
  como os outros modos.
- `gpt` recusa uma saída que é um dos arquivos de entrada e, fora do
  Windows, apaga os arquivos temporários quando um sinal interrompe
  `gpt -o`. No Windows, ele deixa de procurar o `nasm` e as ferramentas do
  binutils no diretório atual antes do `PATH`.
- Correções de segurança na tradução para C (trigraphs e inteiros com zeros
  à esquerda), no assembly x86 (bytes de controle em strings e `imprima`
  de função sem retorno), nos nomes começando com `@` passados ao `ld`, no
  `chmod` de `gpt -o`, nos breakpoints do depurador e nos caracteres de
  controle das mensagens de erro.
- O `configure` liga as proteções do compilador e do ligador disponíveis
  (`--disable-hardening` desliga), e os pacotes binários trazem o `COPYING`.

## 1.4.0 - 2026-10-26

- O executável nativo e a tradução para C conferem os índices de matriz e
  encerram com a mensagem do interpretador quando um índice sai dos limites.
- O ELF gerado deixa de mapear código, dados e pilha com permissão de
  escrita e execução ao mesmo tempo.
- Sem `-o`, o executável recebe o nome do arquivo fonte, sem o diretório e a
  extensão, e não mais o identificador de `algoritmo <nome>;`, que permitia
  a um fonte substituir outro arquivo do diretório atual.
- Divisão e módulo por zero encerram o programa nos três modos com uma
  mensagem, a linha do operador e código de saída 1, e o executável nativo
  passa a dividir números negativos corretamente.
- Uma recursão sem fim deixa de derrubar o interpretador com falha de
  segmentação e termina com uma mensagem de pilha esgotada.
- Cada `leia()` do executável nativo lê exatamente uma linha, também de um
  pipe ou arquivo, e no Windows ele passa a ler entrada redirecionada.
- No depurador (`-H`), as mensagens do host têm tamanho limitado, o XML
  enviado é escapado, endereços IPv6 são aceitos e uma falha de conexão é
  avisada.
- `gpt -v` e `gpt -h` saem com código 0, e o `bin/gpt` do pacote Linux vem
  com permissão de execução.

## 1.3.0 - 2026-10-16

- Manual convertido para Markdown com Sphinx, revisado e publicado no Read
  the Docs (<https://gportugol.readthedocs.io/>). O PDF continua anexado à
  release, que agora traz também o tarball do código-fonte.
- O binário para Windows passa a ser compilado no UCRT64 do MSYS2 e depende
  da UCRT, incluída no Windows 10 e no Windows Server 2016 em diante.
- `gpt -i` termina com código 1 quando o programa tem erro de sintaxe ou
  semântico, e `gpt -o` falha quando o `nasm` falha ou não é encontrado.
- `gpt -o` procura o `nasm` no diretório do próprio `gpt`, então o pacote
  para Windows funciona sem colocar o `nasm` no `PATH`.
- Arquivos salvos com BOM UTF-8 passam a ser aceitos, e arquivos que não
  estão em UTF-8 são rejeitados com uma mensagem que indica a codificação.
- No interpretador, `retorne` dentro de laços ou de um `se` passa a encerrar
  a função, como no executável nativo e na tradução para C.
- Correção de falhas de segmentação ao chamar uma variável como função, ao
  declarar uma matriz com dimensões e tipo errados e ao traduzir para C uma
  função que retorna um literal vazio.
- `gpt -o` roda o `nasm` sem shell, então espaços e caracteres especiais no
  nome do executável ou no caminho temporário deixam de quebrar a compilação
  ou de executar comandos, e o arquivo temporário respeita o `TMPDIR`.
- Suíte de regressão que compara a saída dos três modos de execução, e CI
  compilando com `-Wall -Wextra -Werror`.

## 1.2.0 — 2026-01-06

- Novo site oficial do projeto e ampliação da documentação, agora
  padronizada em Markdown.
- Geração e publicação automática do manual em PDF (LaTeX) como parte da release.
- Adição de novos exemplos de código instalados com o projeto.
- Migração do mecanismo de expressões regulares para PCRE2.
- Melhorias no sistema de build e na integração contínua, com builds e testes
  automatizados em GNU/Linux e Windows (MinGW64).
- Limpeza geral do código-fonte, correção de warnings e melhorias de estabilidade.
- Refatoração do manual, com ajustes de layout, codificação UTF-8 e correções na
  geração do PDF.

## 1.1 — 2010-03-24

- Implementação da nova estrutura de repetição `repita`.
- Suporte à instrução `retorne` no bloco principal.
- Correção do bug #83 (ver Mantis).
- Correções na impressão de valores lógicos, nulos e literais.
- Correções na representação e manipulação de números reais.

## 1.0.2a — 2008-12-11

- Correções de compatibilidade na compilação com GCC 4.4.

## 1.0.2 — 2008-06-24

- O GPT passou a depender da biblioteca `libgportugol`.
- Correções de compatibilidade na compilação com GCC 4.3.

## 1.0.1 — 2008-03-18

- Suporte exclusivo a arquivos fonte codificados em UTF-8.
- Novo instalador para sistemas Microsoft Windows.
- Integração do compilador com o Notepad++ no Windows.
- Adição do script `gptshell.bat` para facilitar o uso no Windows.
- Correções em flags de tradução do compilador.
- Diversas correções de bugs.

## 1.0 — 2006-04-08

- Primeira versão estável do GPT.
- Inclusão da biblioteca padrão (`base.gpt`) com funções básicas.
- Melhorias no módulo de depuração.
- Revisão e correção das mensagens de erro de compilação.
- Correções importantes na compilação em GNU/Linux (formato ELF).
- Correções extensivas em compilação, tradução e interpretação.
- Suporte à compilação de algoritmos com múltiplos arquivos.
- Variável de ambiente `GPT_INCLUDE` para inclusão automática de algoritmos.
- Atualização da documentação, manual e páginas man.
- O nome do algoritmo passa a ser usado como nome do executável.

## 0.9.2 — 2006-04-05

- Correção de bug na avaliação de expressões aritméticas.

## 0.9.1 — 2006-03-31

- Correção de bug de compilação relacionado à função `leia`.

## 0.9b — 2006-03-08

- Implementação da geração de código executável (x86, PE/ELF).
- Backend NASM.
- Port do GPT para Microsoft Windows (testado com MinGW32).
- Diversas correções de bugs.

## 0.8b — 2006-01-27

- Primeira versão pública do GPT.
- Funcionalidades iniciais:
  - Interpretação e depuração de algoritmos.
  - Tradução de algoritmos para C.
  - Compilação de algoritmos usando o GCC como backend.
