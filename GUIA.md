# Guia do Kairos v0.6

O Kairos 0.5 tem mais de 100 comandos, funcoes e consultas. Aqui vai um resumo em grupos, cada um com um exemplo curto para copiar e rodar (`kairos exemplo.kai`).

## 1. Básico: variáveis, contas e texto

`guardar`, `mostrar`, `somar`, `subtrair`, `multiplicar`, `dividir`, `ler`, `tamanho`, `maiusculas`, `minusculas`, `pedaco`, `separar`, `substituir`, `aparar`, `posicao_de`, `comeca_com`, `termina_com`

```
guardar "Kairos" em nome
guardar 10 em x
somar x 5
multiplicar x 2
mostrar maiusculas(nome), " tem ", tamanho(nome), " letras"
mostrar "x vale ", x
mostrar "pedaco: ", pedaco(nome, 1, 3)
```

## 2. Decisões e repetições

`se`, `senao se`, `senao`, `enquanto`, `para`, `para cada`, `parar`, `continuar`, `e`, `ou`, `nao`, `esperar`

```
para i de 1 ate 5
    se i == 2
        continuar
    senao se i == 5
        parar
    fim
    mostrar "volta ", i
fim
guardar 3 em n
enquanto n > 0 e nao n == 1
    mostrar "n = ", n
    subtrair n 1
fim
```

## 3. Listas

`lista`, `adicionar`, `remover`, `ordenar`, `tamanho`, `juntar`, `contem`, `xs[2]`

```
guardar lista(30, 10, 20) em xs
adicionar xs 40
ordenar xs
mostrar juntar(xs, ", ")
mostrar "tem 20? ", contem(xs, 20), " | primeiro: ", xs[1]
para cada item em xs
    mostrar "item ", item
fim
```

## 4. Tarefas (funções) e blocos

`tarefa`, `retornar`, `chamar`, `bloco`, `depende`, `rodar`, `ativar`, `desativar`, `usar`, `falhar`

```
tarefa dobro(a)
    retornar a * 2
fim
bloco preparar
    mostrar "preparando: ", dobro(21)
fim
bloco concluir depende preparar
    mostrar "concluido"
fim
rodar preparar
rodar concluir
```

## 5. Matemática e tipos

`abs`, `raiz`, `potencia`, `resto`, `arredondar`, `piso`, `teto`, `minimo`, `maximo`, `aleatorio`, `formatar`, `inteiro`, `decimal`, `texto`, `tipo`, `disponivel`

```
mostrar raiz(144), " ", potencia(2, 8), " ", resto(17, 5)
mostrar arredondar(3.14159, 2), " ", piso(2.9), " ", teto(2.1)
mostrar minimo(4, 9), " ", maximo(4, 9), " ", abs(0 - 7)
mostrar "dado: ", aleatorio(1, 6)
mostrar tipo(3), " ", tipo("oi"), " ", tipo(2.5)
mostrar "bateria informada? ", disponivel(bateria_nivel)
```

## 6. Consultas ao aparelho

`ram_total`, `ram_livre`, `ram_usada`, `ram_percentual`, `disco_total`, `disco_livre`, `disco_usado`, `disco_percentual`, `bateria_nivel`, `bateria_carregando`, `cpu_nucleos`, `cpu_modelo`, `cpu_uso`, `sistema_nome`, `sistema_versao`, `arquitetura`, `modelo`, `rede_conectada`, `wifi_nome`, `wifi_forca`, `ip_local`, `ligado_ha`, `hora`, `minuto`, `dia`, `mes`, `ano`

```
mostrar "Sistema: ", sistema_nome, " ", arquitetura
mostrar "RAM: ", ram_usada, " de ", ram_total, " MB (", ram_percentual, "%)"
mostrar "Disco livre: ", disco_livre, " GB"
mostrar "CPU: ", cpu_nucleos, " nucleos"
se disponivel(bateria_nivel)
    mostrar "Bateria: ", bateria_nivel, "%"
senao
    mostrar "Sem bateria informada"
fim
mostrar "Hoje: ", dia, "/", mes, "/", ano
```

## 7. Arquivos e pastas

`escrever`, `acrescentar`, `ler_arquivo`, `linhas_de`, `existe`, `e_pasta`, `tamanho_arquivo`, `data_arquivo`, `listar_pasta`, `criar_pasta`, `copiar`, `mover`, `renomear`, `listar` (com filtros), `achados`, `tamanho_total`, `apagar` (desligado por padrão)

```
criar_pasta "teste_kairos"
escrever "teste_kairos/a.txt" "primeira linha" sobrescrever
acrescentar "teste_kairos/a.txt" "segunda linha"
mostrar ler_arquivo("teste_kairos/a.txt")
mostrar "linhas: ", tamanho(linhas_de("teste_kairos/a.txt"))
mostrar "tamanho (MB): ", tamanho_arquivo("teste_kairos/a.txt")
listar todos em "teste_kairos" limite 10
mostrar "achados: ", achados
```

## 8. Memória e estruturas

`reservar`, `liberar`, `escrever ... como`, `ler_memoria`, `preencher`, `copiar`, `proteger`, `tamanho`, `bytes_usados`, `protecao`, `endereco`, `memoria_reservada`, `estrutura`, `campos`, `hexadecimal`, `binario`, `de_hexadecimal`, `bytes_de`, `reinterpretar`, `mapear`, `desmapear`

```
reservar 16 bytes em dados
escrever dados 1000 em 1 como inteiro32
mostrar "lido: ", ler_memoria(dados, 1, "inteiro32")
mostrar "255 em hexa: ", hexadecimal(255)
estrutura jogador
    vidas inteiro32
    nome texto 16
fim
reservar estrutura jogador em j
guardar 3 em j["vidas"]
escrever j "Ana" em "nome"
mostrar ler_memoria(j, "nome"), " tem ", j["vidas"], " vidas"
liberar dados
liberar j
```

## 9. Processos, CPU e sistema

`processo_id`, `processo_pai`, `processo_memoria`, `processo_info`, `processo_vivo`, `esperar_processo`, `encerrar`, `cpu_frequencia`, `cpu_prioridade`, `afinidade`, `definir_prioridade`, `definir_afinidade`, `usuario_id`, `e_root`, `termux_api`, `acessivel`, `limite_sistema`, `dispositivos`, `info_dispositivo`

```
mostrar "pid ", processo_id, " usa ", processo_memoria, " MB"
mostrar "nome: ", processo_info(processo_id, "nome")
mostrar "nucleos permitidos: ", afinidade()
mostrar "prioridade: ", cpu_prioridade
mostrar "pode escrever aqui? ", acessivel(".", "escrita")
mostrar "limite de arquivos: ", limite_sistema("arquivos")
```

## 10. Código externo (precisa de --nativo) e aparelho

`biblioteca`, `chamar_nativa`, `existe_nativa`, `descarregar`, `iniciar_processo`, `notificar`, `vibrar`, `lanterna`, `limite_passos`, `sair`

```
# rode com: kairos --nativo programa.kai
guardar sistema_nome == "Windows" em win
se win
    biblioteca "msvcrt.dll" em m
senao
    biblioteca "libm.so.6" em m
fim
mostrar "pow(2, 10) = ", chamar_nativa(m, "pow", "decimal", 2, 10)
descarregar m
# no celular (com Termux:API): notificar "Kairos" "Terminei!"
```

## 11. Erros, permissões, argumentos e bibliotecas (novo na 0.6)

`tentar`, `se_falhar`, `ultimo_erro`, `permitir`, `argumento`, `total_argumentos`, `usar`, `--instalar`, `--bibliotecas`

```
tentar
    mostrar "tentando dividir..."
    guardar 10 / 0 em x
se_falhar
    mostrar "deu erro: ", ultimo_erro
fim
guardar separar("maca,banana,uva", ",") em frutas
para cada f em frutas
    mostrar "fruta: ", aparar(f)
fim
mostrar substituir("ola mundo", "mundo", "Kairos")
mostrar "argumentos recebidos: ", total_argumentos()
```

Para liberar recursos perigosos, escreva no programa `permitir nativo` (ou `apagar`, `internet`, `tudo`). O Kairos pergunta uma vez. No editor do Windows, use as caixas de seleção. Para usar bibliotecas: `usar "nome"`, ou `kairos --instalar nome` para baixar uma oficial.

Tudo que esta no LEIA-ME completo (dentro do instalador) vale tambem aqui. Nao ha limite de uso: combine os grupos como quiser.
