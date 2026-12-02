# Kairos (v0.4.1)

Linguagem de programação de script em português, escrita em C puro em um único arquivo. Projetada para ser simples de ler e escrever, mantendo recursos próximos ao baixo nível (controle direto de memória, mapeamento de arquivos, estruturas sem preenchimento e chamadas nativas).

## Como compilar

**Linux e Android (Termux):**
```bash
cc -O2 kairos_0.4.1.c -o kairos -lm -pthread -ldl

# Execução padrão (modo seguro)
./kairos programa.kai

# Liberar carregamento de bibliotecas (.so) e processos
./kairos --nativo programa.kai

# Liberar o comando de apagar arquivos
./kairos --apagar programa.kai

# Liberar tudo
./kairos --tudo programa.kai

