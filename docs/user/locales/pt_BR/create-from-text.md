# Criar a partir de texto

Use **Tools → Create from text** para transformar texto estilo rider em uma cena inicial. Revise o resultado gerado antes de usá-lo como documentação do espetáculo.

## Dados de entrada e fluxo de trabalho

Texto colado, `.txt` arquivos e `.pdf` arquivos são suportados; PDFs têm seu texto extraído antes de analisar.

1. Abra **Tools → Create from text** e colar texto ou carregar um arquivo de rider.
2. Escolha **Apply filter** para limpar linhas de candidatos, em seguida, revisar e editar o texto filtrado.
3. Escolha **Create**.
4. Se **Resolve fixture types** abre porque as definições de refletor exigem resolução, revisam as resoluções propostas e escolhem **Resolve and create** para confirmar o plano e iniciar quaisquer downloads selecionados.

## Identificação do tipo de refletor

Tipos conhecidos usam o dicionário de refletor ativo. Para tipos não resolvidos, revise sugestões de compartilhamento de GDTF Share em cache, use **Use suggested** para uma correspondência confiável, ou **Search...** para escolher um perfil. Você pode corrigir um tipo na tabela e limpar **Create** para omitir os refletores dessa linha, mantendo outros elementos do rider.

Abrir a revisão não requer login. Uma aquisição ou download de primeiro catálogo pode exigir isso. Os mapeamentos aceitos são lembrados para os pilotos posteriores somente após a confirmação. Cancelar antes da criação deixa o conteúdo da cena e os mapeamentos do dicionário inalterados.

### Perfil genérico alternativo

**Use generic** fornece um fallback de uma importação sem salvar um mapeamento fictício. Um catálogo ausente, entrada cancelada ou falha de rede ainda permite a criação Genérica. Os erros de download, validação, modo, autenticação ou dicionário recuperáveis recuam apenas para o tipo afetado; a importação restante continua.

### Modos DMX

Escolha o modo pretendido explicitamente quando um perfil tiver vários modos. Clique duas vezes no **Mode** célula para revisar as escolhas. Sugestões sem um modo escolhido usam o fallback genérico. As alterações confirmadas do modo de dicionário são salvas após **Resolve and create**.

## Conteúdo criado e regras de análise

Dependendo do texto, o fluxo de trabalho cria refletores, treliças, guisas/motores e objetos de cena, como telas. As entradas de controle de tela/vídeo não são tratadas como luminárias.

Padrões úteis incluem quantidades (`12 Spot`), linhas combinadas (`8 Wash + 4 Beam`), posições como `LX1`, `FLOOR` e `SIDES`, e treliça/tubulação ou iça entradas. Importação de Rider [preferências](preferences.md#importação) controle patching automático, organização de camada e colocação LX padrão.

Use Adicionar treliça → Vara de iluminação ou digite `1 PIPE 14m PARA LX1`. Clique duas vezes na linha da treliça para editar comprimento, diâmetro externo e espessura opcional em mm. O início do eixo e os refletores permanecem fixos. Cilindros antigos continuam como objetos. PSTG e MVR permitem edição com metadados Perastage. A malha não certifica capacidade de carga.

## Preenchimento automático e validação

O editor sugere palavras-chave comuns e termos de dicionário local. Use Up/Down para navegar, Enter ou Tab para aceitar, e Esc para fechar sugestões.

Após a criação, verifique as tabelas Fixtures, Trusses, Supports e Objects, modos DMX e patch. Verificar colocação em [2D e 3D](views.md), salvar PSTG e [exportação MVR](opening-mvr-files.md#exportar-mvr) se necessário.

Para contratos detalhados de análise e colocação, consulte [Regras texto-a-cena](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/text_to_scene_rules.md).
