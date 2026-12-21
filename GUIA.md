# Guia do Kairos v0.8

O Kairos 0.8 tem mais de 150 comandos, funcoes e consultas. Aqui vai um resumo em grupos, cada um com um exemplo curto para copiar e rodar (`kairos exemplo.kai`).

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

`abs`, `raiz`, `raiz_n`, `potencia`, `resto`, `arredondar`, `piso`, `teto`, `minimo`, `maximo`, `aleatorio`, `pi`, `euler`, `seno`, `cosseno`, `tangente`, `arco_seno`, `arco_cosseno`, `arco_tangente`, `exponencial`, `logaritmo`, `logaritmo_natural`, `logaritmo_10`, `formatar`, `inteiro`, `decimal`, `texto`, `tipo`, `disponivel`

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
mostrar "RAM: ", ram_usada, " de ", ram_total, " (", ram_percentual, ")"
mostrar "Disco livre: ", disco_livre
mostrar "CPU: ", cpu_nucleos, " nucleos"
se disponivel(bateria_nivel)
    mostrar "Bateria: ", bateria_nivel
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
mostrar "pid ", processo_id, " usa ", processo_memoria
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

## 11. Erros, permissões, argumentos e bibliotecas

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


## 12. Mapas

`mapa`, `chaves`, `valores`, `tem`, `pegar`, `tamanho`, `remover`, `m["chave"]`

```
guardar mapa("nome", "Ana", "idade", 30) em pessoa
guardar "SP" em pessoa["cidade"]
mostrar pessoa["nome"], " tem ", pessoa["idade"], " anos"
mostrar tem(pessoa, "email"), " ", pegar(pessoa, "email", "sem email")
remover pessoa "idade"
para cada chave em pessoa
    mostrar chave, " => ", pessoa[chave]
fim
```

## 13. Texto com `{ }`, escolher e constantes

`$"..."`, `escolher`, `caso`, `constante`

```
guardar "Ana" em nome
guardar 3 em itens
mostrar $"{nome} comprou {itens} itens"
constante 100 em LIMITE
escolher itens
    caso 1
        mostrar "um"
    caso 2, 3
        mostrar "poucos"
    senao
        mostrar "muitos"
fim
```

## 14. JSON e datas

`json_ler`, `json_texto`, `agora`, `data_criar`, `data_ler`, `data_parte`, `data_formatar`, `dias_entre`, `somar_dias`

```
guardar json_ler("{\"nome\": \"Ana\", \"notas\": [7, 8.5, 10]}") em aluno
mostrar aluno["nome"], " ", aluno["notas"][2]
mostrar json_texto(aluno, 2)
guardar data_criar(2026, 12, 20, 14, 5, 9) em d
mostrar data_formatar(d, "dd/mm/aaaa hh:mi:ss")
mostrar "faltam ", dias_entre(d, data_criar(2027, 1, 1)), " dias para 2027"
mostrar data_formatar(somar_dias(d, 30), "aaaa-mm-dd")
```

## 15. Módulos e testes na linguagem

`usar ... como`, `testar`, `afirmar`, `afirmar_igual`, `em_teste`, `--testar`, `--verificar`, `--repl`

```
usar "matematica" como m
mostrar m.fatorial(5), " ", m.mdc(48, 18)
testar "fatorial"
    afirmar_igual m.fatorial(5), 120
    afirmar m.mdc(48, 18) == 6, "mdc errado"
fim
```

Rode com `kairos --testar programa.kai`: os blocos `testar` só rodam nesse modo. Com `kairos --verificar programa.kai` o Kairos confere o programa inteiro sem rodar. Com `kairos --repl` você digita linha por linha.

## 16. Unidades de medida

`512 MB`, `5 min`, `20%`, `converter`, `medida`, `sem_unidade`, `unidade_de`

Unidades: `B KB MB GB TB` (dados), `ms s min h d` (tempo), `mm cm m km` (distância), `g kg` (massa) e `%`.

```
guardar 512 MB em a
guardar a + 1 GB em b
mostrar b
mostrar converter(b, "GB")
mostrar 100 + 10%
mostrar 5 min > 200 s
mostrar 90 min / 1 h
mostrar tipo(a), " ", unidade_de(a), " ", sem_unidade(a)
esperar 500 ms
```

Somar medidas do mesmo tipo converte sozinho. Somar tipos diferentes (`1 MB + 1 s`) dá erro. Um número sem unidade combinado com uma medida vale na unidade da medida (`bateria_nivel < 20`). `10 % 3` continua sendo o resto da divisão.

## 17. Histórico de variáveis

`historico`, `sem_historico`, `desfazer`, `anterior`, `historico_de`, `mudancas`

```
guardar 1 em x
historico x 3
guardar 2 em x
guardar 3 em x
guardar 4 em x
mostrar anterior(x), " ", anterior(x, 2)
mostrar historico_de(x)
mostrar mudancas(x)
desfazer x
mostrar x
```

`historico x 3` liga o histórico guardando até 3 valores antigos (sem o número, guarda 32). Só as variáveis que você ligar guardam histórico. Em listas e mapas o histórico guarda a referência, não o conteúdo.

## 18. Transações em arquivos

`transacao`, `se_falhar`, `cancelar_transacao`

```
criar_pasta "teste_transacao"
escrever "teste_transacao/a.txt" "original"
tentar
    transacao
        escrever "teste_transacao/a.txt" "novo" sobrescrever
        escrever "teste_transacao/b.txt" "b"
        falhar "deu problema"
    fim
se_falhar
    mostrar "falhou: ", ultimo_erro
fim
mostrar ler_arquivo("teste_transacao/a.txt"), " ", existe("teste_transacao/b.txt")
```

Se algo falhar dentro de `transacao`, os arquivos criados, mudados, copiados, movidos ou apagados voltam ao que eram. Sem `se_falhar`, o erro continua depois de desfazer. `cancelar_transacao` desfaz e sai do bloco sem erro. Transações podem ficar uma dentro da outra.

## 19. Reagir ao aparelho e blocos em grafo

`quando`, `vigiar`, `parar_vigia`, `entradas`, `saidas`, `planejar`, `em_paralelo`, `com_dependencias`, `forcar`

```
guardar 0 em n
quando n >= 3, a cada 100 ms, uma_vez
    mostrar "n chegou a 3"
fim
quando n >= 5, a cada 100 ms
    mostrar "fim"
    parar_vigia
fim
quando verdadeiro, a cada 150 ms, sempre
    somar n 1
fim
vigiar por 5 s
mostrar "saiu com n=", n
```

Uma regra `quando` dispara quando a condição passa de falsa para verdadeira. Com `sempre`, dispara a cada checagem enquanto for verdadeira; com `uma_vez`, só na primeira vez. O tempo padrão entre checagens é 1 s. As regras só rodam dentro de `vigiar` (ou `vigiar por tempo`). Exemplo para o celular: `quando bateria_nivel < 20, a cada 1 min` com `notificar "Bateria baixa"` dentro.

Blocos também podem declarar o que leem e o que geram. O Kairos pula o bloco se as saídas estão mais novas que as entradas:

```
criar_pasta "teste_grafo"
escrever "teste_grafo/entrada.txt" "x" sobrescrever
bloco compilar entradas "teste_grafo/entrada.txt" saidas "teste_grafo/saida.txt"
    mostrar "compilando"
    escrever "teste_grafo/saida.txt" "ok" sobrescrever
fim
planejar compilar
rodar compilar
rodar compilar
rodar compilar forcar
```

`rodar nome com_dependencias` roda primeiro os blocos de que ele depende. `rodar nome em_paralelo com 4` roda ao mesmo tempo os blocos que não dependem um do outro (até 4). No Windows, o `em_paralelo` roda um de cada vez. Variáveis mudadas dentro de um bloco paralelo não voltam para o programa principal. Um bloco sem `saidas` sempre roda.
