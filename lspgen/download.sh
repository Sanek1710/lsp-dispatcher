wget https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/metaModel/metaModel.schema.json
wget https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/metaModel/metaModel.json

python3 -m datamodel_code_generator --input metaModel.schema.json --output models.py

python3 main.py > $0
