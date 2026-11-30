# Lab work 2 — codec lossless

Implementação em C++20 do item 4. O programa aceita imagens PGM (P5), PPM (P6) e
RAW monocromáticas de 8 ou 16 bits. A descodificação reproduz o ficheiro
original byte a byte, incluindo o cabeçalho e qualquer sufixo de PGM/PPM.
O código-fonte C++ está na pasta `scr/`, separado por responsabilidades.

## Ficheiros do programa

- `main.cpp`: contém a função `main`, a interface de comandos, as mensagens e
  métricas. Interpreta opções, abre os ficheiros e chama as funções do codec.
- `codec.cpp/.hpp`: percorre a imagem em blocos e coordena a previsão, as
  transformações, os modos Rice/adaptativo/run, o contentor `.iclc` e a reconstrução.
- `image_format.cpp/.hpp`: interpreta cabeçalhos PGM/PPM, calcula dimensões,
  preserva o cabeçalho e converte samples conforme a profundidade/endianess.
  Usa `vector` da biblioteca padrão para gerir o cabeçalho em memória.
- `predictor.cpp/.hpp`: implementa MED, a transformação reversível de cor PPM
  e a classificação de vizinhanças em 365 contextos de gradientes.
- `zigzag.cpp/.hpp`: converte erros assinados em símbolos não negativos e
  recupera os erros originais na descodificação.
- `rice.cpp/.hpp`: codifica Rice com `k` fixo, corridas de resíduos zero e
  Golomb adaptativo por contexto, usando buffers de bits e bytes.
- `Makefile`: compila os módulos com C++20, `-O3` e LTO, e cria os executáveis
  `img`, `img_lossless_enc` e `img_lossless_dec`.

O cabeçalho de formatos importa `vector` com `using std::vector`, e `main.cpp`
importa `string` com `using std::string`. Assim os tipos podem ser escritos sem
o prefixo `std::` nos locais em que são usados.

## Compilar

```sh
make
```

O build gera `img`, `img_lossless_enc` e `img_lossless_dec`. É necessário um
compilador C++20, como `g++`, e a biblioteca padrão de C++.

## Comandos por formato

Executa estes comandos a partir da pasta `Codec_Lossless`. Substitui `NOME_IMG`
pelo nome sem extensão, por exemplo `bird` ou `tulips`. Cria as pastas de saída
se necessário:

```sh
mkdir -p Compressed_Files Reconstructed_Files
```

### PGM

Comprimir:

```sh
./img_lossless_enc ../datasets/imgs-pgm8/NOME_IMG.pgm Compressed_Files/NOME_IMG_pgm.iclc
```

Descomprimir:

```sh
./img_lossless_dec Compressed_Files/NOME_IMG_pgm.iclc Reconstructed_Files/NOME_IMG.pgm
```

Comparar:

```sh
cmp ../datasets/imgs-pgm8/NOME_IMG.pgm Reconstructed_Files/NOME_IMG.pgm
```

### PPM

Comprimir:

```sh
./img_lossless_enc ../datasets/imgs-ppm/NOME_IMG.ppm Compressed_Files/NOME_IMG_ppm.iclc
```

Descomprimir:

```sh
./img_lossless_dec Compressed_Files/NOME_IMG_ppm.iclc Reconstructed_Files/NOME_IMG.ppm
```

Comparar:

```sh
cmp ../datasets/imgs-ppm/NOME_IMG.ppm Reconstructed_Files/NOME_IMG.ppm
```

### RAW de 8 bits

Indica as linhas e colunas. A pasta `imgs-raw8` não existe no dataset atual;
troca `PASTA_RAW8/IMAGEM.raw` pelo caminho do teu RAW de 8 bits.

Comprimir:

```sh
./img_lossless_enc -rows LINHAS -cols COLUNAS -bpp 8 PASTA_RAW8/IMAGEM.raw Compressed_Files/IMAGEM_raw8.iclc
```

Descomprimir:

```sh
./img_lossless_dec Compressed_Files/IMAGEM_raw8.iclc Reconstructed_Files/IMAGEM.raw
```

Comparar:

```sh
cmp PASTA_RAW8/IMAGEM.raw Reconstructed_Files/IMAGEM.raw
```

### RAW de 16 bits

O dataset atual usa RAW big-endian. Exemplo com ERIS, que tem 2046 linhas e
2048 colunas:

Comprimir:

```sh
./img_lossless_enc -rows 2046 -cols 2048 -bpp 16 -be ../datasets/imgs-raw16/ERIS.2024-01-01T06:15:12.592_u16be-1x2046x2048.raw Compressed_Files/ERIS_raw16.iclc
```

Descomprimir:

```sh
./img_lossless_dec Compressed_Files/ERIS_raw16.iclc Reconstructed_Files/ERIS.raw
```

Comparar:

```sh
cmp ../datasets/imgs-raw16/ERIS.2024-01-01T06:15:12.592_u16be-1x2046x2048.raw Reconstructed_Files/ERIS.raw
```

Para um RAW little-endian, troca `-be` por `-le`. Nos nomes deste dataset,
`1x4200x2154` significa um canal, 4200 linhas e 2154 colunas.

O `cmp` deve usar o mesmo caminho indicado como saída na descompressão. Se
preferires comparar em `/tmp`, indica esse caminho também na descompressão; por
exemplo, usa `/tmp/reconstructed_NOME_IMG.pgm` nas duas linhas.

Se a saída já existir, o programa acrescenta ` (1)`, ` (2)`, etc. antes da
extensão e mostra o caminho usado. Nesse caso, usa esse nome apresentado no
terminal nas operações seguintes.

## Formatos aceites

### PGM binário (P5)

PGM representa uma imagem monocromática: cada pixel tem um sample. O cabeçalho
fornece largura, altura e `maxval`; o codec usa 8 bits se `maxval <= 255` e
16 bits caso contrário. No PGM de 16 bits, os bytes dos samples seguem a ordem
big-endian definida pelo formato. O cabeçalho original é guardado sem
normalização, e os samples passam pelo preditor MED, ZigZag e Rice adaptativo
por contexto ou Rice de parâmetro fixo.

### PPM binário (P6)

PPM guarda três samples intercalados por pixel, na ordem vermelho, verde e azul.
Também usa 8 bits ou 16 bits conforme `maxval`; os samples de 16 bits são
big-endian. Antes da predição, o codec aplica uma transformação reversível:

```text
G' = G
R' = R - G
B' = B - G
```

Assim, o canal verde é preservado e os outros dois canais passam a guardar
diferenças em relação a ele. O decoder recupera `R = R' + G'`, `G = G'` e
`B = B' + G'`. Como a transformação é reversível, não descarta informação.
Depois aplica MED, ZigZag e Rice adaptativo por contexto ou Rice fixo a cada
um dos três canais transformados.

### RAW monocromático

RAW não tem cabeçalho. Por isso, ao comprimir é necessário indicar linhas e
colunas. A profundidade predefinida é 8 bits; para 16 bits usa-se `-bpp 16`.
Indica também a ordem dos bytes com `-be` ou `-le`; sem opção explícita, o
padrão para 16 bits é big-endian. O tamanho do ficheiro tem de corresponder
exatamente às dimensões e à profundidade indicadas. Os samples seguem MED,
ZigZag e um dos dois modos Rice, sem transformação de cor.

## Etapas da compressão

1. A interface identifica o formato e recolhe as dimensões, canais, profundidade
   e endianess. Para PGM/PPM, o módulo de formatos analisa o cabeçalho; para
   RAW, esses dados vêm das opções da linha de comandos.
2. O codec lê no máximo 4096 pixels por bloco. Mantém duas linhas de valores
   transformados para calcular previsões, em vez de guardar a imagem inteira
   na memória.
3. Em cada sample, o preditor MED usa o vizinho à esquerda (`L`), o de cima
   (`A`) e o diagonal superior esquerdo (`C`). Se `C >= max(L,A)`, prevê
   `min(L,A)`; se `C <= min(L,A)`, prevê `max(L,A)`; nos restantes casos,
   prevê `L + A - C`. O encoder guarda a diferença entre o valor real e a
   previsão. Em imagens suaves e junto a arestas, essa diferença tende a ser
   pequena.
4. ZigZag mapeia o erro assinado `e` para um inteiro não negativo: `2e` se
   `e >= 0`, e `-2e - 1` se `e < 0`. Assim, erros pequenos positivos e
   negativos continuam a resultar em números pequenos, adequados aos códigos
   Golomb/Rice.
5. Para cada bloco, calcula-se o custo Rice fixo e das corridas de zeros numa
   passagem sobre os resíduos, e constrói-se o candidato Golomb adaptativo. Nos
   modos Rice fixo e corridas, ZigZag recebe o resíduo MED sem normalização de
   sinal. No modo adaptativo, os gradientes locais escolhem um de 365 contextos
   por componente; o sinal do contexto normaliza o resíduo e cada contexto
   ajusta o seu próprio `k`. O modelo mantém estado entre blocos adaptativos.
6. O bloco usa o modo elegível de menor tamanho entre Golomb adaptativo, Rice
   fixo, corridas de zeros e samples literais. O contentor inteiro só é
   guardado se ficar menor que a imagem original.
7. O contentor `.iclc` regista formato, dimensões, endianess, cabeçalho PNM
   original, blocos e um CRC32C de 32 bits, guardado num campo de 64 bits.
   O CRC deteta corrupção acidental, mas não autentica o conteúdo. Qualquer
   sufixo depois do raster PGM/PPM também é preservado.
8. No fim, compara-se o contentor inteiro com o original. Se o contentor não
   for menor, é removido e a interface informa que não guardou a compressão.
   Portanto, o programa não deixa no disco um resultado maior que a entrada.

## Etapas da descompressão

O decoder valida a assinatura do contentor atual e os seus metadados, recupera
o cabeçalho PNM original e percorre os blocos. Os blocos literais são copiados
diretamente. Nos modos Rice fixo e corridas (modos 0 e 3), lê resíduos MED
ZigZag sem normalização pelo sinal do contexto. No modo adaptativo (modo 2),
recalcula o contexto, desfaz a normalização do sinal e reconstrói o sample com
MED. Para PPM também inverte as diferenças de cor. No final,
escreve os bytes na endianess original, repõe o sufixo PNM e compara o checksum.
Se o contentor estiver truncado ou o checksum divergir, a descodificação falha.

## Notas de medição

Depois de comprimir, o programa apresenta os tamanhos original e do resultado
tentado, a taxa `original/resultado` (maior é melhor), a percentagem de redução
e o tempo e débito em MiB/s. Se não houver redução, informa que não guardou o
ficheiro. Depois de descomprimir, apresenta o tempo e o débito de saída em MiB/s.

Os tempos dependem do processador, do sistema de ficheiros e do tipo de imagem.
O Makefile ativa otimizações para desempenho. Os ficheiros `.ppm.gz` têm de ser
descomprimidos antes: o codec recebe PPM binário, não arquivos gzip. Para
comparar codecs no relatório, calcular
`bits por pixel = 8 × tamanho comprimido / número de pixels`.
