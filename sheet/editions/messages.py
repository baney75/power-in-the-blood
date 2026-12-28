"""Replace literal UI strings at build time so each reader carries one language."""
import json

# English, Spanish, French, Simplified Chinese, Traditional Chinese
MESSAGES = """Damaged copy. Ask for the file again.|Archivo dañado. Pide otra copia.|Fichier endommagé. Demandez une autre copie.|文件损坏，请重新获取。|檔案損壞，請重新取得。
Reading the photos|Leyendo las fotos|Lecture des photos|正在读取照片|正在讀取照片
That file isn't a picture this browser can open.|Elige otra foto.|Choisissez une autre photo.|请选择其他照片。|請選擇其他照片。
No dots could be read in that photo. Get closer, and make sure it's sharp.|Acércate y toma una foto nítida.|Approchez-vous et prenez une photo nette.|请靠近拍摄清晰照片。|請靠近拍攝清晰照片。
So close. A few more sharp photos should do it.|Añade unas fotos más.|Ajoutez quelques photos nettes.|请再添加几张清晰照片。|請再加入幾張清晰照片。
Opening the Bible|Abriendo la Biblia|Ouverture de la Bible|正在打开圣经|正在開啟聖經
This copy was damaged on the way. Please get another one.|Archivo dañado. Pide otra copia.|Fichier endommagé. Demandez une autre copie.|文件损坏，请重新获取。|檔案損壞，請重新取得。
The camera didn't open. You can take photos instead.|Usa fotos en su lugar.|Utilisez des photos.|无法打开相机，请选择照片。|無法開啟相機，請選擇照片。
Nearly there|Ya casi está|Presque fini|即将完成|即將完成
Good. Now slide slowly to the parts that are still empty.|Pasa a las zonas vacías.|Visez les zones vides.|请慢慢移向空白区域。|請慢慢移向空白區域。
Good. Add photos of the parts that are still empty.|Añade fotos de las zonas vacías.|Ajoutez des photos des zones vides.|请添加空白区域的照片。|請加入空白區域的照片。
I can see the dots, but not clearly. Get closer, and hold still.|Acércate sin moverte.|Approchez-vous sans bouger.|请靠近并保持稳定。|請靠近並保持穩定。
Fill the picture with dots, from about a hand's width away.|Llena la imagen de puntos.|Cadrez les points de près.|请让圆点充满画面。|請讓圓點充滿畫面。
This page is newer than this reader. Open the reader's web page again to get the latest one.|Usa un lector más reciente.|Utilisez un lecteur plus récent.|请使用新版阅读器。|請使用新版閱讀器。
The dots were read, but they hold something other than this Bible.|Hoja incorrecta.|Mauvaise feuille.|纸张不匹配。|紙張不符。
This device ran out of room to open it. Close other tabs and apps, and try again.|Cierra otras aplicaciones y vuelve a intentarlo.|Fermez les autres applications et réessayez.|内存不足，请关闭其他应用后重试。|記憶體不足，請關閉其他應用程式後重試。
 doesn't have that verse.| no contiene ese versículo.| ne contient pas ce verset.| 中没有这节经文。| 中沒有這節經文。
No verse has those words.|No se encontraron versículos.|Aucun verset trouvé.|未找到经文。|找不到經文。
Making the sheet...|Preparando la hoja…|Préparation de la feuille…|正在生成纸张…|正在產生紙本…
Print both sides at 100% on a 600 dpi laser printer.|Imprime ambas caras al 100% con láser a 600 ppp.|Imprimez recto verso à 100 % au laser à 600 ppp.|用600 dpi激光打印机按100%双面打印。|使用600 dpi雷射印表機以100%雙面列印。
Could not make the sheet. Try again.|No se pudo crear la hoja. Reintenta.|Création impossible. Réessayez.|生成失败，请重试。|產生失敗，請重試。
Can't share here. Save the file and pass it on.|Guarda el archivo para compartirlo.|Enregistrez le fichier pour le partager.|请保存文件后分享。|請儲存檔案後分享。
Could not save. Try again.|No se pudo guardar. Reintenta.|Échec de l’enregistrement. Réessayez.|保存失败，请重试。|儲存失敗，請重試。"""
MARKUP = """That's all of it. Opening the Bible.|Abriendo la Biblia.|Ouverture de la Bible.|正在打开圣经。|正在開啟聖經。
This takes about a minute, and only the first time.|La primera vez tarda un minuto.|Environ une minute la première fois.|首次打开约需一分钟。|首次開啟約需一分鐘。
One file under 1 MB. Open it in a browser to read or make more copies offline.|Abre el archivo de menos de 1 MB en el navegador para leerlo o copiarlo sin conexión.|Ouvrez ce fichier de moins de 1 Mo dans un navigateur pour le lire ou le copier hors ligne.|在浏览器中打开文件即可离线阅读或复制，大小不到1 MB。|在瀏覽器中開啟檔案即可離線閱讀或複製，大小不到1 MB。
Offline, both sides|Sin conexión, dos caras|Hors ligne, recto verso|离线双面|離線雙面
Read the Bible you scanned|Leer la Biblia escaneada|Lire la Bible numérisée|阅读已扫描的圣经|閱讀已掃描的聖經
Looking for the dots|Buscando puntos|Recherche des points|正在查找圆点|正在尋找圓點"""


def localize(html, lang):
    index = ["en", "es", "fr", "zh-Hans", "zh-Hant"].index(lang)
    for line in MESSAGES.splitlines():
        parts = line.split("|")
        key = json.dumps(parts[0])
        if key not in html:
            raise ValueError(key)
        html = html.replace(key, json.dumps(parts[index]))
    for line in MARKUP.splitlines():
        parts = line.split("|")
        if parts[0] not in html:
            raise ValueError(parts[0])
        html = html.replace(parts[0], parts[index].encode("ascii", "xmlcharrefreplace").decode())
    noun = ["", "Resultados", "Résultats", "经文", "經文"][index]
    limit = ["", "primeros 100", "100 premiers", "前100条", "前100筆"][index]
    start = html.index("`${hits.length.toLocaleString()}")
    end = html.index("`",start+1)
    return html[:start] + json.dumps(noun+" ") + '+hits.length+(hits.length>100?' + json.dumps(" ("+limit+")") + ':"")' + html[end+1:]
