# Kairos (v0.5.1)

Linguagem de script em português, escrita em C puro, em um único arquivo.
Fácil de ler e de escrever, com acesso direto a memória, arquivos, processos,
CPU, rede, bateria e bibliotecas nativas. Funciona em Android (Termux) e Windows.

## Windows
1. Abra a aba Releases e baixe o arquivo `kairos_0.5.1_windows.zip`.
2. Extraia o zip (botão direito, "Extrair tudo").
3. Abra o Prompt de Comando na pasta extraída e rode:

       kairos.exe programa.kai

## Android (Termux)
    pkg install clang
    cc -O2 kairos_0.5.1.c -o kairos -lm -pthread -ldl
    ./kairos programa.kai

## Compilar no Windows (opcional, com MinGW)
    gcc -O2 kairos_0.5.1.c -o kairos.exe -lws2_32 -liphlpapi -lpsapi -lshell32 -ladvapi32

## Opções (desligadas por padrão, por segurança)
    --nativo   libera biblioteca, chamar_nativa e iniciar_processo
    --apagar   libera o comando apagar
    --tudo     libera os dois

## Observações
- Alguns comandos só existem no celular: vibrar, lanterna, temperatura e dispositivos.
- A versão do Windows ainda está em teste.
