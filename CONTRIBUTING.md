<!-- SPDX-FileCopyrightText: 2026 KSTM Modern contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Contribuindo com o KSTM Modern

Obrigado pelo interesse! Contribuições são bem-vindas.

## Licença e créditos

Ao enviar uma contribuição você concorda em licenciá-la sob
**GPL-3.0-or-later**. Todo arquivo novo deve conter cabeçalho SPDX
(`SPDX-FileCopyrightText` e `SPDX-License-Identifier`) ou estar coberto por
`REUSE.toml`. Rode `reuse lint` antes de abrir um pull request.

Não copie código dos projetos legados KSTM ou gSTM. Use-os apenas como
referência de comportamento e formato de arquivo.

## Fluxo de desenvolvimento

1. Descreva o problema ou recurso em uma issue.
2. Escreva ou atualize os testes primeiro (TDD é esperado para domínio,
   command builder, config, importadores e supervisão de processos).
3. Implemente a menor mudança que faça os testes passarem.
4. Rode build, testes e verificações de estilo localmente:

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
find src tests -type f \( -name '*.cpp' -o -name '*.h' \) \
  -print0 | xargs -0 clang-format --dry-run --Werror
reuse lint
```

Para reproduzir as verificações de segurança da pipeline:

```bash
run-clang-tidy -p build/debug -quiet -header-filter="^${PWD}/src/" "${PWD}/src"
cppcheck --enable=warning,performance,portability --std=c++20 \
  --inline-suppr --suppress=missingIncludeSystem --suppress=unknownMacro \
  --error-exitcode=1 -I src src
flawfinder --minlevel=4 --error-level=4 --quiet src
trivy fs --scanners vuln,secret,misconfig --severity HIGH,CRITICAL \
  --ignore-unfixed --exit-code 1 .
bash scripts/security/scan-runtime-deps.sh /tmp/kstm-runtime-rootfs grype-deps.sarif
```

## Diretrizes

- C++20, Qt 6 Widgets e KDE Frameworks 6; o alvo é KDE Plasma 6.7.5 ou
  superior, sem foco em distribuição específica. Evite dependências
  desnecessárias.
- Nunca execute `ssh` via shell; use argumentos em lista.
- Não armazene senhas, chaves privadas ou tokens.
- Mantenha o bind padrão `127.0.0.1` e nunca adicione `-g` implicitamente.
- Preserve o comportamento padrão de verificação de chave de host do OpenSSH.
- Mudanças de esquema JSON exigem incremento de `version` e teste de
  migração/compatibilidade.
- Atualize a documentação e o `CHANGELOG.md` quando o comportamento visível
  mudar.

## Testes de integração

Os testes de integração usam o `sshd` local e chaves temporárias; não precisam
de rede externa nem de privilégios especiais (no container, `sshd` roda como
root com `UsePAM yes`). Eles são habilitados por
`-DKSTM_BUILD_INTEGRATION_TESTS=ON` e ficam em `tests/integration/`.
