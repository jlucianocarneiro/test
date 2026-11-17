#!/bin/bash
# Fire TV Stick 3rd Gen - Cleanup & Optimization Script
# Gera relatorio em Markdown com todos os resultados
# Diferencia entre pacotes desativados (disable-user) e desinstalados (uninstall)

REPORT="$HOME/firestick-report.md"
DEVICE="192.168.15.76:5555"

log() {
    echo "$1" >> "$REPORT"
}

disable_pkg() {
    local pkg="$1"
    local desc="$2"
    echo ">>> Desativando: $desc ($pkg)"
    result=$(adb -s "$DEVICE" shell pm disable-user "$pkg" 2>&1)
    if echo "$result" | grep -q "disabled-user"; then
        log "| \`$pkg\` | $desc | disabled-user |"
    elif echo "$result" | grep -q "Unknown package"; then
        log "| \`$pkg\` | $desc | Nao encontrado (OK) |"
    else
        log "| \`$pkg\` | $desc | Erro: \`$result\` |"
    fi
}

uninstall_pkg() {
    local pkg="$1"
    local desc="$2"
    echo ">>> Desinstalando: $desc ($pkg)"
    result=$(adb -s "$DEVICE" shell pm uninstall -k --user 0 "$pkg" 2>&1)
    if echo "$result" | grep -q "Success"; then
        log "| \`$pkg\` | $desc | desinstalado |"
    elif echo "$result" | grep -q "Unknown package"; then
        log "| \`$pkg\` | $desc | Nao encontrado (OK) |"
    else
        log "| \`$pkg\` | $desc | Erro: \`$result\` |"
    fi
}

# Inicio do relatorio
cat > "$REPORT" << 'HEADER'
# Fire TV Stick 3rd Gen - Relatorio de Limpeza e Otimizacao

**Data:** DATEPLACEHOLDER
**Dispositivo:** Fire TV Stick 3a Geracao
**IP:** 192.168.15.76

---

## 1. Conexao ADB

HEADER

sed -i "s/DATEPLACEHOLDER/$(date '+%Y-%m-%d %H:%M:%S')/" "$REPORT"

# Verificar conexao
echo "=== Verificando conexao ADB ==="
adb connect "$DEVICE" > /dev/null 2>&1
sleep 2
adb_status=$(adb -s "$DEVICE" get-state 2>&1)
if [ "$adb_status" = "device" ]; then
    log "Conexao: **OK** (device)"
else
    log "Conexao: **FALHOU** ($adb_status)"
    log ""
    log "> Verifique se a depuracao ADB esta ativa no Fire Stick."
    echo "ERRO: Fire Stick nao conectado. Verifique ADB Debugging."
    echo "Relatorio parcial salvo em: $REPORT"
    exit 1
fi

log ""

# Informacoes do dispositivo
log "## 2. Informacoes do Dispositivo"
log ""
log "| Propriedade | Valor |"
log "|---|---|"

model=$(adb -s "$DEVICE" shell getprop ro.product.model 2>&1)
android_ver=$(adb -s "$DEVICE" shell getprop ro.build.version.release 2>&1)
fireos_ver=$(adb -s "$DEVICE" shell getprop ro.build.version.name 2>&1)
sdk=$(adb -s "$DEVICE" shell getprop ro.build.version.sdk 2>&1)
cpu=$(adb -s "$DEVICE" shell getprop ro.product.cpu.abi 2>&1)
mem_total=$(adb -s "$DEVICE" shell cat /proc/meminfo 2>&1 | grep MemTotal | awk '{print $2" "$3}')
mem_free=$(adb -s "$DEVICE" shell cat /proc/meminfo 2>&1 | grep MemAvailable | awk '{print $2" "$3}')
storage=$(adb -s "$DEVICE" shell df /data 2>&1 | tail -1 | awk '{print "Total: "$2", Usado: "$3", Livre: "$4}')

log "| Modelo | \`$model\` |"
log "| Android | \`$android_ver\` |"
log "| Fire OS | \`$fireos_ver\` |"
log "| SDK | \`$sdk\` |"
log "| CPU | \`$cpu\` |"
log "| RAM Total | \`$mem_total\` |"
log "| RAM Livre | \`$mem_free\` |"
log "| Armazenamento | \`$storage\` |"
log ""

# Reducao de animacoes
log "## 3. Reducao de Animacoes"
log ""
log "| Configuracao | Resultado |"
log "|---|---|"

for setting in window_animation_scale transition_animation_scale animator_duration_scale; do
    result=$(adb -s "$DEVICE" shell settings put global "$setting" 0.5 2>&1)
    verify=$(adb -s "$DEVICE" shell settings get global "$setting" 2>&1)
    log "| \`$setting\` | Definido para \`$verify\` |"
done

log ""

# Desativar streaming nao utilizado (disable-user: reversivel facilmente)
log "## 4. Streaming Desativado (nao utilizado)"
log ""
log "Metodo: \`pm disable-user\` — apps permanecem no sistema, apenas desativados."
log ""
log "| Pacote | App | Status |"
log "|---|---|---|"

disable_pkg "com.globo.globotv" "Globoplay"
disable_pkg "tv.pluto.android" "Pluto TV"
disable_pkg "com.cbs.ca" "Paramount+"
disable_pkg "com.crunchyroll.crunchyroid" "Crunchyroll"
disable_pkg "com.brasilparalelo.athena" "Brasil Paralelo"
disable_pkg "com.amazon.minitv.android.app" "Amazon MiniTV"

log ""

# Desativar bloatware Amazon (disable-user)
log "## 5. Bloatware Amazon Desativado"
log ""
log "Metodo: \`pm disable-user\` — apps permanecem no sistema, apenas desativados."
log ""
log "| Pacote | App | Status |"
log "|---|---|---|"

disable_pkg "com.amazon.tahoe" "Amazon Shopping"
disable_pkg "com.amazon.shoptv.client" "Amazon Shop TV"
disable_pkg "com.amazon.shoptv.firetv.client" "Amazon Shop Fire TV"
disable_pkg "com.amazon.venezia" "Amazon Appstore"
disable_pkg "com.amazon.bueller.photos" "Amazon Photos"
disable_pkg "com.amazon.bueller.music" "Amazon Music"
disable_pkg "com.amazon.gamehub" "Amazon Game Hub"
disable_pkg "com.amazon.cloud9" "Silk Browser"
disable_pkg "com.amazon.recess" "Amazon Kids"
disable_pkg "com.amazon.storm.lightning.tutorial" "Tutorial Amazon"
disable_pkg "com.amazon.tmm.tutorial" "Tutorial TMM"
disable_pkg "com.amazon.tv.notificationcenter" "Central de Notificacoes"
disable_pkg "com.amazon.sneakpeek" "Sneak Peek (previews)"
disable_pkg "com.amazon.tv.support" "Amazon Support"
disable_pkg "com.amazon.ftv.screensaver" "Screensaver Amazon"

log ""

# Desinstalar apps de terceiros nao utilizados (uninstall: libera espaco)
log "## 6. Apps de Terceiros Desinstalados"
log ""
log "Metodo: \`pm uninstall -k --user 0\` — removidos para o usuario atual, dados preservados (\`-k\`)."
log ""
log "| Pacote | App | Status |"
log "|---|---|---|"

uninstall_pkg "cm.aptoidetv.pt" "Aptoide TV (substituido por Open Shelf)"

log ""
log "### Como reinstalar apps desinstalados"
log ""
log "Apps removidos com \`uninstall -k --user 0\` podem ser restaurados com:"
log ""
log "\`\`\`bash"
log "adb connect 192.168.15.76:5555"
log "adb shell cmd package install-existing <pacote>"
log "\`\`\`"
log ""
log "Exemplo para Aptoide TV:"
log "\`\`\`bash"
log "adb shell cmd package install-existing cm.aptoidetv.pt"
log "\`\`\`"
log ""
log "> **Nota:** o flag \`-k\` preserva os dados do app. Se os dados tambem"
log "> foram removidos, reinstale via Amazon Appstore ou APK."
log ""

# Trocar launcher
log "## 7. Troca de Launcher para FLauncher"
log ""
log "| Pacote | App | Status |"
log "|---|---|---|"

disable_pkg "com.amazon.tv.launcher" "Amazon Launcher"
disable_pkg "com.amazon.firehomestarter" "Amazon Home Starter"

log ""

# Apps mantidos
log "## 8. Apps Mantidos (ativos)"
log ""
log "| App | Pacote |"
log "|---|---|"
log "| Open Shelf | \`io.github.wingedpanther.openshelf\` |"
log "| FLauncher | \`me.efesser.flauncher\` |"
log "| SmartTube | \`org.smarttube.stable\` |"
log "| VLC | \`org.videolan.vlc\` |"
log "| Netflix | \`com.netflix.ninja\` |"
log "| Disney+ | \`com.disney.disneyplus\` |"
log "| HBO Max | \`com.hbo.hbonow\` |"
log "| Apple TV+ | \`com.apple.atve.amazon.appletv\` |"
log "| Amazon Prime Video | (sistema) |"
log ""

# Estado final
log "## 9. Estado Final"
log ""

mem_free_after=$(adb -s "$DEVICE" shell cat /proc/meminfo 2>&1 | grep MemAvailable | awk '{print $2" "$3}')
storage_after=$(adb -s "$DEVICE" shell df /data 2>&1 | tail -1 | awk '{print "Total: "$2", Usado: "$3", Livre: "$4}')

log "| Metrica | Valor |"
log "|---|---|"
log "| RAM Livre (apos limpeza) | \`$mem_free_after\` |"
log "| Armazenamento (apos limpeza) | \`$storage_after\` |"
log ""

# Legenda de status
log "## 10. Legenda de Status"
log ""
log "| Status | Significado | Como reverter |"
log "|---|---|---|"
log "| \`disabled-user\` | Desativado — app ainda no sistema, nao executa | \`adb shell pm enable <pacote>\` |"
log "| \`desinstalado\` | Removido para o usuario — dados preservados com \`-k\` | \`adb shell cmd package install-existing <pacote>\` |"
log "| \`Nao encontrado (OK)\` | Pacote nao existe nesta versao do Fire OS | Nenhuma acao necessaria |"
log ""

log "## 11. Como Reverter"
log ""
log "### Reativar um app desativado (disabled-user)"
log "\`\`\`bash"
log "adb connect 192.168.15.76:5555"
log "adb shell pm enable <pacote>"
log "\`\`\`"
log ""
log "### Reinstalar um app desinstalado"
log "\`\`\`bash"
log "adb connect 192.168.15.76:5555"
log "adb shell cmd package install-existing <pacote>"
log "\`\`\`"
log ""
log "### Restaurar o launcher Amazon"
log "\`\`\`bash"
log "adb shell pm enable com.amazon.tv.launcher"
log "adb shell pm enable com.amazon.firehomestarter"
log "\`\`\`"
log ""
log "### Restaurar animacoes padrao"
log "\`\`\`bash"
log "adb shell settings put global window_animation_scale 1.0"
log "adb shell settings put global transition_animation_scale 1.0"
log "adb shell settings put global animator_duration_scale 1.0"
log "\`\`\`"
log ""
log "### Reset completo (factory reset)"
log "Se algo der errado: **Configuracoes > My Fire TV > Restaurar padroes de fabrica**"
log ""
log "---"
log "*Relatorio gerado automaticamente em $(date '+%Y-%m-%d %H:%M:%S')*"

echo ""
echo "============================================"
echo " CONCLUIDO!"
echo " Relatorio salvo em: $REPORT"
echo "============================================"
