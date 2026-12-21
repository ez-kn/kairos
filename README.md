# Kairos (v0.8)

Linguagem de programação de script em português, escrita em C puro, em **um único arquivo**.
Fácil de ler e de escrever, e com acesso direto ao aparelho: arquivos, memória, processos,
CPU, RAM, disco, bateria, rede e bibliotecas nativas.

Funciona em **Windows** e em **Android (Termux)**.

```
guardar "Kairos" em nome
mostrar "Olá, ", nome, "!"
para i de 1 ate 3
    mostrar "volta ", i
fim
```

---

## Windows

1. Abra a aba **Releases** e baixe o arquivo `Kairos_0.8_Windows.zip`.
2. Extraia o zip inteiro (botão direito, **Extrair tudo**).
3. Dê dois cliques em `kairos.exe`. Abre o **editor do Kairos**:
   escreva o programa na caixa de cima e clique em **Rodar** (ou aperte F5).
   O resultado aparece na caixa de baixo.

Outros jeitos, pelo terminal (Prompt de Comando) na pasta extraída:

```
kairos exemplos\ola.kai
```

Se o Windows mostrar o aviso azul "O Windows protegeu seu computador", clique em
**Mais informações** e depois em **Executar assim mesmo**. É normal em programas novos, sem assinatura.

O editor é escuro. Programas que perguntam (comando `ler`) usam o campo de baixo da janela.
As caixas **Nativo**, **Apagar** e **Internet** liberam esses recursos só para aquela execução.

---

## Android (Termux)

Instale o Termux e use **um** dos dois jeitos abaixo.

### Jeito 1: com o instalador `.txt` (não precisa de GitHub no celular)

1. Na aba **Releases**, baixe o arquivo `kairos_0.8_instalar.txt`. Ele vai para a pasta Downloads.
2. Abra o Termux e libere o acesso aos arquivos (só na primeira vez; toque em Permitir):

```
termux-setup-storage
```

3. Rode o instalador:

```
bash ~/storage/downloads/kairos_0.8_instalar.txt
```

Ele cria a pasta `~/kairos`, compila o Kairos e roda alguns testes. Quando aparecer **PRONTO**, use:

```
cd ~/kairos
./kairos exemplos/ola.kai
```

Se o navegador salvou o arquivo com outro nome (por exemplo, com um número no final), use esse nome no comando.

### Jeito 2: pelo link do GitHub (baixa só o Kairos, sem exemplos)

Cole no Termux:

```
pkg install -y clang curl
curl -LO https://raw.githubusercontent.com/ez-kn/kairos/main/kairos_0.8.c
cc -O2 kairos_0.8.c -o kairos -lm -pthread -ldl
./kairos --versao
```

Para rodar um programa seu: `./kairos programa.kai`

---

## Compilar no Windows (opcional)

Precisa do MinGW (por exemplo, w64devkit):

```
gcc -O2 kairos_0.8.c -o kairos.exe -lws2_32 -liphlpapi -lpsapi -lshell32 -ladvapi32 -lgdi32 -lcomdlg32
```

---

## Novidades da 0.8

- **Valores sem limite fixo:** textos, listas e programas bem maiores que antes.
- **Mapas** (`mapa`, `chaves`, `valores`, `tem`, `pegar`), **texto com `{ }`** (`$"..."`), **`escolher` / `caso`**, **`constante`**.
- **JSON** (`json_ler`, `json_texto`) e **datas** (`agora`, `data_criar`, `data_formatar`, `dias_entre`, `somar_dias`).
- **Módulos:** `usar "matematica" como m` e depois `m.fatorial(5)`. Seno, cosseno, logaritmo, `pi` e outras já vêm no Kairos.
- **Testes na linguagem:** blocos `testar`, `afirmar` e `afirmar_igual`, com `kairos --testar`.
- **Unidades de medida:** `512 MB`, `5 min`, `20%`, com conversão automática (`converter`).
- **Histórico de variáveis:** `historico x`, `anterior(x)`, `desfazer x`.
- **Transações:** `transacao ... fim` desfaz as mudanças em arquivos se algo falhar.
- **`quando` e `vigiar`:** regras que reagem a condições do aparelho (bateria, RAM, hora...).
- **Blocos em grafo:** `entradas` e `saidas` fazem o Kairos pular o que já está atualizado; `rodar ... em_paralelo` roda blocos independentes ao mesmo tempo; `planejar` mostra o plano.
- **Terminal interativo** (`--repl`) e **verificação** (`--verificar`).

As consultas de memória, disco e porcentagem (`ram_livre`, `disco_livre`, `bateria_nivel`...) agora trazem a unidade
junto (`2048 MB`, `80%`). Para obter só o número, use `sem_unidade(valor)`.

---

## Opções (desligadas por padrão, por segurança)

```
kairos --nativo programa.kai   libera biblioteca, chamar_nativa e iniciar_processo
kairos --baixar programa.kai   libera baixar bibliotecas da internet
kairos --apagar programa.kai   libera o comando apagar
kairos --tudo programa.kai     libera nativo, apagar e internet
```

Outras opções (não liberam nada, só ajudam a escrever programas):

```
kairos --repl                  abre um terminal interativo: digite uma linha e veja o resultado
kairos --verificar programa.kai   confere o programa inteiro e aponta os problemas, sem rodar nada
kairos --testar programa.kai   roda também os blocos "testar" do programa e mostra quantos passaram
```

No Termux, use `./kairos` no lugar de `kairos`.

---

## Permissões e bibliotecas

Para o programa usar recursos perigosos, escreva nele `permitir nativo`, `permitir apagar`,
`permitir internet` ou `permitir tudo`. O Kairos **pergunta uma vez** (no editor, use as caixas).
Bibliotecas nunca podem se dar permissão sozinhas.

```
usar "texto"                       # procura nas pastas de bibliotecas
usar "https://site/arquivo.kai"    # baixa (precisa de permissão para internet)
```

No terminal: `kairos --instalar nome` baixa uma biblioteca oficial e `kairos --bibliotecas` lista as instaladas.
O download usa o programa `curl` (já vem no Windows 10; no Termux: `pkg install curl`).

---

## Aprender a usar

- O arquivo **GUIA.md** tem os comandos em grupos, cada um com um exemplo curto (os grupos 12 a 19 são as novidades da 0.8).
- A pasta `exemplos` (no zip do Windows e no instalador do Termux) tem programas prontos.
- O arquivo `LEIA-ME.txt` (junto com os exemplos) tem a lista completa de comandos.

Regras rápidas: um comando por linha, blocos terminam com `fim`, comentário começa com `#`,
a primeira posição de uma lista é a 1.

---

## Observações

- Erros podem ser tratados no programa com `tentar` / `se_falhar`. Quando um erro acontece, o Kairos mostra a linha do programa e sugere o nome parecido ("Voce quis dizer ...?").
- Alguns comandos só existem no celular: `vibrar`, `lanterna`, `temperatura` e `dispositivos`.
- Valores que o aparelho não informa aparecem como `indisponivel`.
- A versão do Windows ainda está em teste.
- O Kairos ainda está em desenvolvimento (versão 0.x).
