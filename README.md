# Kairos (v0.5.1)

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

1. Abra a aba **Releases** e baixe o arquivo `Kairos_0.5.1_Windows.zip`.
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

Observação: no editor, o comando `ler` (que pergunta algo ao usuário) não funciona. Para programas que
perguntam, use o terminal.

---

## Android (Termux)

Instale o Termux e use **um** dos dois jeitos abaixo.

### Jeito 1: com o instalador `.txt` (não precisa de GitHub no celular)

1. Na aba **Releases**, baixe o arquivo `kairos_0.5.1_instalar.txt`. Ele vai para a pasta Downloads.
2. Abra o Termux e libere o acesso aos arquivos (só na primeira vez; toque em Permitir):

```
termux-setup-storage
```

3. Rode o instalador:

```
bash ~/storage/downloads/kairos_0.5.1_instalar.txt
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
curl -LO https://raw.githubusercontent.com/ez-kn/kairos/main/kairos_0.5.1.c
cc -O2 kairos_0.5.1.c -o kairos -lm -pthread -ldl
./kairos --versao
```

Para rodar um programa seu: `./kairos programa.kai`

---

## Compilar no Windows (opcional)

Precisa do MinGW (por exemplo, w64devkit):

```
gcc -O2 kairos_0.5.1.c -o kairos.exe -lws2_32 -liphlpapi -lpsapi -lshell32 -ladvapi32 -lgdi32 -lcomdlg32
```

---

## Opções (desligadas por padrão, por segurança)

```
kairos --nativo programa.kai   libera biblioteca, chamar_nativa e iniciar_processo
kairos --apagar programa.kai   libera o comando apagar
kairos --tudo programa.kai     libera os dois
```

No Termux, use `./kairos` no lugar de `kairos`.

---

## Aprender a usar

- O arquivo **GUIA.md** tem os comandos em grupos, cada um com um exemplo curto.
- A pasta `exemplos` (no zip do Windows e no instalador do Termux) tem programas prontos.
- O arquivo `LEIA-ME.txt` (junto com os exemplos) tem a lista completa de comandos.

Regras rápidas: um comando por linha, blocos terminam com `fim`, comentário começa com `#`,
a primeira posição de uma lista é a 1.

---

## Observações

- Alguns comandos só existem no celular: `vibrar`, `lanterna`, `temperatura` e `dispositivos`.
- Valores que o aparelho não informa aparecem como `indisponivel`.
- A versão do Windows ainda está em teste.
- O Kairos ainda está em desenvolvimento (versão 0.x).
