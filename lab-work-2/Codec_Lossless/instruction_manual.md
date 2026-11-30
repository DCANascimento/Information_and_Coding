# Lab work 2 — codec lossless
Questão 4, parte 2:
* Implementação em C
* Aceita imagens PGM, PPM e RAW monocromáticas de 8 ou 16 bits
* A descodificação reproduz o ficheiro original byte a byte, incluindo o cabeçalho e qualquer sufixo de PGM/PPM

## Comandos
## Compilar programa
```sh
make
```
O build gera `img`, `img_lossless_enc` e `img_lossless_dec`. O projeto só
depende de um compilador C11 e da biblioteca C padrão.


# Comprimir, descomprimir e comparar ficheiros

# PGM
Comprimir
./img_lossless_enc ../datasets/imgs-pgm8/`nome_img.pgm` Compressed_Files/`nome_img_pgm.iclc`
./img_lossless_enc ../datasets/imgs-pgm8/${NOME_IMG}.pgm Compressed_Files/${NOME_IMG}_pgm.iclc

Descomprimir
./img_lossless_dec Compressed_Files/`nome_img_pgm.iclc` Reconstructed_Files/`nome_img.pgm`
./img_lossless_dec Compressed_Files/${NOME_IMG}_pgm.iclc Reconstructed_Files/${NOME_IMG}.pgm

Comparar
cmp ../datasets/imgs-pgm8/${NOME_IMG}.pgm Reconstructed_Files/${NOME_IMG}.pgm


# PPM
Comprimir
./img_lossless_enc ../datasets/imgs-ppm/${NOME_IMG}.ppm Compressed_Files/${NOME_IMG}_ppm.iclc
./img_lossless_enc ../datasets/imgs-ppm/kodak/${NOME_IMG}.ppm Compressed_Files/${NOME_IMG}_ppm.iclc

Descomprimir
./img_lossless_dec Compressed_Files/${NOME_IMG}_ppm.iclc Reconstructed_Files/${NOME_IMG}.ppm

Comparar
cmp ../datasets/imgs-ppm/${NOME_IMG}.ppm Reconstructed_Files/${NOME_IMG}.ppm


# RAW de 8 bits

Comprimir
./img_lossless_enc -rows LINHAS -cols COLUNAS -bpp 8 ../datasets/imgs-raw8/${NOME_IMG}.raw Compressed_Files/${NOME_IMG}_raw8.iclc

Descomprimir
./img_lossless_dec Compressed_Files/${NOME_IMG}_raw8.iclc Reconstructed_Files/${NOME_IMG}.raw

Comparar
cmp CAMINHO/IMAGEM.raw Reconstructed_Files/IMAGEM.raw


# RAW de 16 bits
Para big-endian:
Comprimir 
./img_lossless_enc -rows 2046 -cols 2048 -bpp 16 -be ../datasets/imgs-raw16/ERIS.2024-01-01T06:15:12.592_u16be-1x2046x2048.raw Compressed_Files/ERIS_1x2046x2048_be_raw16.iclc
  
Descomprimir
./img_lossless_dec Compressed_Files/ERIS_1x2046x2048_be_raw16.iclc Reconstructed_Files/ERIS.raw
  
Comparar
cmp ../datasets/imgs-raw16/ERIS.2024-01-01T06:15:12.592_u16be-1x2046x2048.raw Reconstructed_Files/ERIS.raw
  
 Para little-endian: basta substituir "be" por "le"
 
 
 ## Funcionamento

O encoder lê a imagem em blocos de pixels e mantém apenas duas linhas para
prever os próximos valores. Em cada componente aplica o preditor MED, que
combina os vizinhos à esquerda, acima e na diagonal. Para PPM usa uma
transformação reversível para guardar o verde e as diferenças vermelho-verde
e azul-verde, aproveitando a correlação entre canais.

Os erros assinados são mapeados para inteiros não negativos e codificados com
Rice. O parâmetro Rice é escolhido por bloco a partir dos próprios erros. Se
um bloco não ficar menor que os samples originais, os seus bytes são guardados
literalmente. Se a imagem toda não comprimir, o contentor muda para cópia
literal, evitando aumentar desnecessariamente o tamanho do resultado.

Nos modos Rice fixo e corridas, o ZigZag recebe diretamente o resíduo MED. Só
no modo adaptativo o gradiente escolhe um contexto e o respetivo sinal normaliza
o resíduo antes da codificação.

O contentor inclui dimensões, formato, ordem dos bytes, cabeçalho original e
um CRC32C de 32 bits, guardado no campo de 64 bits do cabeçalho. O decoder
valida-o ao terminar. O CRC deteta corrupção acidental; não é uma assinatura
nem uma proteção contra alterações maliciosas.
Assim, a memória de imagem usada pelo codec é proporcional à largura e ao
tamanho do bloco, não ao número total de pixels.

## Notas de medição

Os tempos dependem do processador, do sistema de ficheiros e do tipo de
imagem. A implementação foi concebida para percorrer cada pixel uma vez e
usar buffers pequenos. Imagens fotográficas tendem a comprimir melhor; imagens
com ruído podem usar blocos literais. Para comparar codecs no relatório, medir
separadamente o tempo de encoder e decoder em cada dataset e calcular
`bits por pixel = 8 × tamanho comprimido / número de pixels`.
