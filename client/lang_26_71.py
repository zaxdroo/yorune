#!/usr/bin/env python3
"""Every translated phrase, for the launcher and the in-game menu. Run it to rebuild both tables.

One phrase per line, languages separated by "¦" in this order:
English ¦ Spanish ¦ Portuguese ¦ French ¦ German ¦ Russian ¦ Chinese (simplified) ¦ Japanese
"{}" marks a value filled in at run time; keep them in the same order in every language.
Module names are left in English on purpose: commands and saved configs use them.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent

# Used by the in-game menu (yorune_lang_26_71.h)
MENU = """
Combat¦Combate¦Combate¦Combat¦Kampf¦Бой¦战斗¦戦闘
Visual¦Visual¦Visual¦Visuel¦Visuell¦Визуал¦视觉¦表示
Movement¦Movimiento¦Movimento¦Mouvement¦Bewegung¦Движение¦移动¦移動
Player¦Jugador¦Jogador¦Joueur¦Spieler¦Игрок¦玩家¦プレイヤー
World¦Mundo¦Mundo¦Monde¦Welt¦Мир¦世界¦ワールド
Misc¦Varios¦Diversos¦Divers¦Sonstiges¦Разное¦杂项¦その他
Client¦Cliente¦Cliente¦Client¦Client¦Клиент¦客户端¦クライアント
Enabled¦Activos¦Ativos¦Activés¦Aktiv¦Включено¦已启用¦有効
Favorites¦Favoritos¦Favoritos¦Favoris¦Favoriten¦Избранное¦收藏¦お気に入り
Customize¦Ajustes¦Personalizar¦Personnaliser¦Anpassen¦Настройка¦自定义¦カスタマイズ
STYLE & PRESETS¦ESTILO Y PRESETS¦ESTILO E PRESETS¦STYLE ET PRÉRÉGLAGES¦STIL & VORLAGEN¦СТИЛЬ И ПРЕСЕТЫ¦样式与预设¦スタイルとプリセット
LAYOUT & STYLE¦DISEÑO Y ESTILO¦LAYOUT E ESTILO¦DISPOSITION ET STYLE¦LAYOUT & STIL¦МАКЕТ И СТИЛЬ¦布局与样式¦レイアウトと外観
COLORS & GLASS¦COLORES Y CRISTAL¦CORES E VIDRO¦COULEURS ET VERRE¦FARBEN & GLAS¦ЦВЕТА И СТЕКЛО¦颜色与透明¦色と透明度
OPTIONS & ACTIONS¦OPCIONES Y ACCIONES¦OPÇÕES E AÇÕES¦OPTIONS ET ACTIONS¦OPTIONEN & AKTIONEN¦ПАРАМЕТРЫ И ДЕЙСТВИЯ¦选项与操作¦オプションと操作
LANGUAGE¦IDIOMA¦IDIOMA¦LANGUE¦SPRACHE¦ЯЗЫК¦语言¦言語
Yorune Menu¦Menú Yorune¦Menu Yorune¦Menu Yorune¦Yorune-Menü¦Меню Yorune¦Yorune 菜单¦Yorune メニュー
Active¦Activos¦Ativos¦Actifs¦Aktive¦Активные¦启用中¦有効のみ
Sidebar UI¦Barra lateral¦Barra lateral¦Barre latérale¦Seitenleiste¦Боковая панель¦侧边栏界面¦サイドバー
Classic¦Clásico¦Clássico¦Classique¦Klassisch¦Классика¦经典¦クラシック
Modern¦Moderno¦Moderno¦Moderne¦Modern¦Модерн¦现代¦モダン
Sidebar¦Lateral¦Lateral¦Latéral¦Leiste¦Панель¦侧栏¦サイドバー
MC Look¦Estilo MC¦Visual MC¦Style MC¦MC-Look¦Вид MC¦MC 风格¦MC風
Left Bar¦Barra izq.¦Barra esq.¦Barre gauche¦Leiste links¦Панель слева¦左侧栏¦左バー
Right Bar¦Barra der.¦Barra dir.¦Barre droite¦Leiste rechts¦Панель справа¦右侧栏¦右バー
1 Col¦1 col.¦1 col.¦1 col.¦1 Spalte¦1 колонка¦1 列¦1列
2 Col¦2 col.¦2 col.¦2 col.¦2 Spalten¦2 колонки¦2 列¦2列
3 Col¦3 col.¦3 col.¦3 col.¦3 Spalten¦3 колонки¦3 列¦3列
Cozy¦Amplio¦Amplo¦Aéré¦Locker¦Свободно¦宽松¦ゆったり
Compact¦Compacto¦Compacto¦Compact¦Kompakt¦Плотно¦紧凑¦コンパクト
Inspector¦Inspector¦Inspetor¦Inspecteur¦Inspektor¦Инспектор¦检查器¦詳細パネル
Inline¦En línea¦Na linha¦En ligne¦Inline¦В списке¦内嵌¦インライン
Round¦Redondo¦Redondo¦Rond¦Rund¦Круглые¦圆角¦丸
Soft¦Suave¦Suave¦Doux¦Weich¦Мягкие¦柔和¦やわらか
Sharp¦Recto¦Reto¦Droit¦Eckig¦Острые¦直角¦角
Switch¦Interruptor¦Chave¦Bascule¦Schalter¦Тумблер¦开关¦スイッチ
Dot¦Punto¦Ponto¦Point¦Punkt¦Точка¦圆点¦ドット
Rim¦Borde¦Borda¦Contour¦Rand¦Контур¦边框¦ふち
Accent¦Acento¦Destaque¦Accent¦Akzent¦Акцент¦强调色¦アクセント
Line¦Línea¦Linha¦Ligne¦Linie¦Линия¦线条¦線
Flat¦Plano¦Plano¦Plat¦Flach¦Без¦无¦なし
Solid¦Sólido¦Sólido¦Uni¦Einfarbig¦Сплошной¦纯色¦単色
Grad¦Degradado¦Degradê¦Dégradé¦Verlauf¦Градиент¦渐变¦グラデ
Wave¦Onda¦Onda¦Vague¦Welle¦Волна¦波浪¦ウェーブ
MC Font¦Letra MC¦Fonte MC¦Police MC¦MC-Schrift¦Шрифт MC¦MC 字体¦MC字体
Smooth¦Suave¦Suave¦Lisse¦Glatt¦Гладкий¦平滑¦なめらか
UI Font¦Letra UI¦Fonte UI¦Police UI¦UI-Schrift¦Шрифт UI¦界面字体¦UI字体
Accent R¦Acento R¦Destaque R¦Accent R¦Akzent R¦Акцент R¦强调色 红¦アクセント 赤
Accent G¦Acento V¦Destaque G¦Accent V¦Akzent G¦Акцент G¦强调色 绿¦アクセント 緑
Accent B¦Acento A¦Destaque B¦Accent B¦Akzent B¦Акцент B¦强调色 蓝¦アクセント 青
Base R¦Fondo R¦Base R¦Fond R¦Basis R¦Фон R¦底色 红¦背景 赤
Base G¦Fondo V¦Base G¦Fond V¦Basis G¦Фон G¦底色 绿¦背景 緑
Base B¦Fondo A¦Base B¦Fond B¦Basis B¦Фон B¦底色 蓝¦背景 青
Opacity¦Opacidad¦Opacidade¦Opacité¦Deckkraft¦Непрозрачность¦不透明度¦不透明度
BG Dim¦Oscurecer¦Escurecer¦Assombrir¦Abdunkeln¦Затемнение¦背景变暗¦背景の暗さ
Sidebar W¦Ancho barra¦Largura barra¦Largeur barre¦Leistenbreite¦Ширина панели¦侧栏宽度¦バー幅
Text Scale¦Tamaño texto¦Tam. do texto¦Taille texte¦Textgröße¦Размер текста¦文字大小¦文字サイズ
Tooltips¦Ayudas¦Dicas¦Infobulles¦Tooltips¦Подсказки¦提示¦ヒント
Keybinds¦Teclas¦Teclas¦Touches¦Tasten¦Клавиши¦按键¦キー
Tab Counts¦Contadores¦Contadores¦Compteurs¦Anzahlen¦Счётчики¦数量¦件数
Search Bar¦Buscador¦Busca¦Recherche¦Suchleiste¦Поиск¦搜索栏¦検索バー
Global Find¦Buscar todo¦Busca geral¦Tout chercher¦Überall suchen¦Искать везде¦全局搜索¦全体検索
Animations¦Animaciones¦Animações¦Animations¦Animationen¦Анимации¦动画¦アニメ
Mascot¦Mascota¦Mascote¦Mascotte¦Maskottchen¦Маскот¦看板娘¦マスコット
Title Art¦Portada¦Arte do título¦Écran-titre¦Titelbild¦Заставка¦标题画面¦タイトル絵
Reset Layout¦Restaurar diseño¦Redefinir layout¦Réinit. disposition¦Layout zurück¦Сбросить макет¦重置布局¦配置をリセット
Reset Theme¦Restaurar tema¦Redefinir tema¦Réinit. thème¦Design zurück¦Сбросить тему¦重置主题¦テーマをリセット
Save Now¦Guardar¦Salvar¦Enregistrer¦Speichern¦Сохранить¦立即保存¦保存
Saved!¦¡Guardado!¦Salvo!¦Enregistré !¦Gespeichert!¦Сохранено!¦已保存！¦保存しました
Layout reset¦Diseño restaurado¦Layout redefinido¦Disposition réinitialisée¦Layout zurückgesetzt¦Макет сброшен¦布局已重置¦配置を戻しました
Theme reset¦Tema restaurado¦Tema redefinido¦Thème réinitialisé¦Design zurückgesetzt¦Тема сброшена¦主题已重置¦テーマを戻しました
Keybind¦Tecla¦Tecla¦Touche¦Taste¦Клавиша¦按键¦キー
None¦Ninguna¦Nenhuma¦Aucune¦Keine¦Нет¦无¦なし
Back¦Atrás¦Voltar¦Retour¦Zurück¦Назад¦返回¦戻る
MENU¦MENÚ¦MENU¦MENU¦MENÜ¦МЕНЮ¦菜单¦メニュー
Search...¦Buscar...¦Buscar...¦Chercher...¦Suchen...¦Поиск...¦搜索...¦検索...
Search all...¦Buscar en todo...¦Buscar em tudo...¦Tout chercher...¦Alles durchsuchen...¦Искать везде...¦全部搜索...¦全体を検索...
No matching modules¦Sin resultados¦Nenhum resultado¦Aucun résultat¦Keine Treffer¦Ничего не найдено¦没有匹配的模块¦該当なし
Click the star on a module to pin it¦Pulsa la estrella de un módulo para fijarlo¦Clique na estrela de um módulo para fixar¦Cliquez sur l'étoile d'un module pour l'épingler¦Stern bei einem Modul anklicken zum Anheften¦Нажмите звезду у модуля, чтобы закрепить¦点击模块上的星标即可收藏¦星をクリックして登録
No modules enabled¦No hay módulos activos¦Nenhum módulo ativo¦Aucun module activé¦Keine Module aktiv¦Нет включённых модулей¦没有启用的模块¦有効な機能はありません
No modules in this category¦Categoría vacía¦Categoria vazia¦Catégorie vide¦Kategorie ist leer¦В разделе нет модулей¦此分类没有模块¦このカテゴリは空です
LMB Toggle  |  RMB Settings  |  MMB Bind  |  Ctrl+F Search¦Clic izq. activar  |  Der. ajustes  |  Central tecla  |  Ctrl+F buscar¦Esq. ativar  |  Dir. ajustes  |  Meio tecla  |  Ctrl+F buscar¦Gauche activer  |  Droit réglages  |  Milieu touche  |  Ctrl+F chercher¦Links an/aus  |  Rechts Optionen  |  Mitte Taste  |  Strg+F Suche¦ЛКМ вкл  |  ПКМ настройки  |  СКМ клавиша  |  Ctrl+F поиск¦左键开关  |  右键设置  |  中键绑定  |  Ctrl+F 搜索¦左クリック 切替  |  右 設定  |  中 キー割当  |  Ctrl+F 検索
LMB bind key  |  RMB unbind¦Izq. asignar  |  Der. quitar¦Esq. definir  |  Dir. remover¦Gauche assigner  |  Droit retirer¦Links belegen  |  Rechts lösen¦ЛКМ назначить  |  ПКМ убрать¦左键绑定  |  右键解除¦左 割当  |  右 解除
Press any key  |  ESC cancel  |  BS/DEL clear¦Pulsa una tecla  |  ESC cancelar  |  BS/SUPR borrar¦Aperte uma tecla  |  ESC cancelar  |  BS/DEL limpar¦Appuyez sur une touche  |  ÉCHAP annuler  |  SUPPR effacer¦Taste drücken  |  ESC abbrechen  |  ENTF löschen¦Нажмите клавишу  |  ESC отмена  |  DEL сброс¦按任意键  |  ESC 取消  |  DEL 清除¦キーを押す  |  ESC 中止  |  DEL 消去
Press any key to bind (ESC cancel, BS/DEL clear)¦Pulsa una tecla (ESC cancelar, SUPR borrar)¦Aperte uma tecla (ESC cancela, DEL limpa)¦Appuyez sur une touche (ÉCHAP annule, SUPPR efface)¦Taste drücken (ESC bricht ab, ENTF löscht)¦Нажмите клавишу (ESC отмена, DEL сброс)¦按任意键绑定（ESC 取消，DEL 清除）¦割り当てるキーを押す（ESC 中止、DEL 消去）
Items¦Objetos¦Itens¦Objets¦Items¦Предметы¦物品¦アイテム
Pick an item¦Elige un objeto¦Escolha um item¦Choisis un objet¦Wähle ein Item¦Выберите предмет¦选择物品¦アイテムを選択
Count¦Cantidad¦Quantidade¦Quantité¦Anzahl¦Количество¦数量¦個数
Level¦Nivel¦Nível¦Niveau¦Stufe¦Уровень¦等级¦レベル
Ultimate¦Definitivo¦Supremo¦Ultime¦Ultimativ¦Максимум¦终极¦最強
Clear¦Quitar¦Limpar¦Effacer¦Leeren¦Очистить¦清除¦クリア
Give¦Dar¦Dar¦Donner¦Geben¦Выдать¦给予¦入手
Enchant held¦Encantar mano¦Encantar mão¦Enchanter main¦Hand verzaubern¦Зачаровать¦附魔手持¦手持ちに付与
Only in your own worlds¦Solo en tus propios mundos¦Só nos seus mundos¦Seulement dans tes mondes¦Nur in eigenen Welten¦Только в ваших мирах¦仅限自己的世界¦自分のワールドのみ
Open one of your worlds first¦Abre primero uno de tus mundos¦Abra antes um dos seus mundos¦Ouvre d'abord un de tes mondes¦Öffne zuerst eine deiner Welten¦Сначала откройте свой мир¦请先打开自己的世界¦先に自分のワールドを開いてください
The game has no item list yet¦El juego aún no tiene la lista¦O jogo ainda não tem a lista¦Le jeu n'a pas encore la liste¦Das Spiel hat noch keine Liste¦Список предметов ещё не готов¦游戏还没有物品列表¦アイテム一覧がまだありません
No matching items¦Sin resultados¦Nenhum item encontrado¦Aucun objet trouvé¦Keine Items gefunden¦Ничего не найдено¦没有匹配的物品¦該当なし
Pick an item first¦Elige antes un objeto¦Escolha antes um item¦Choisis d'abord un objet¦Wähle zuerst ein Item¦Сначала выберите предмет¦请先选择物品¦先にアイテムを選択
Inventory full¦Inventario lleno¦Inventário cheio¦Inventaire plein¦Inventar voll¦Инвентарь полон¦物品栏已满¦持ち物がいっぱい
Given!¦¡Entregado!¦Entregue!¦Donné !¦Erhalten!¦Выдано!¦已给予!¦入手しました!
Enchanted!¦¡Encantado!¦Encantado!¦Enchanté !¦Verzaubert!¦Зачаровано!¦已附魔!¦付与しました!
Hold an item first¦Sostén antes un objeto¦Segure antes um item¦Tiens d'abord un objet¦Halte zuerst ein Item¦Возьмите предмет в руку¦请先手持物品¦先にアイテムを持ってください
LMB Pick  |  RMB Take  |  Ctrl+F Search¦Izq. Elegir  |  Der. Tomar  |  Ctrl+F Buscar¦Esq. Escolher  |  Dir. Pegar  |  Ctrl+F Buscar¦Clic G Choisir  |  Clic D Prendre  |  Ctrl+F Chercher¦LMT Wählen  |  RMT Nehmen  |  Strg+F Suchen¦ЛКМ Выбрать  |  ПКМ Взять  |  Ctrl+F Поиск¦左键 选择  |  右键 获取  |  Ctrl+F 搜索¦左 選択  |  右 入手  |  Ctrl+F 検索
"""

# Used by the launcher (launcher/src/lang_table.rs)
LAUNCHER = """
Play¦Jugar¦Jogar¦Jouer¦Spielen¦Играть¦开始¦プレイ
Builds¦Versiones¦Versões¦Versions¦Builds¦Сборки¦版本¦ビルド
Menu style¦Estilo del menú¦Estilo do menu¦Style du menu¦Menüstil¦Стиль меню¦菜单样式¦メニュー外観
Logs¦Registros¦Registros¦Journaux¦Protokolle¦Логи¦日志¦ログ
Settings¦Ajustes¦Ajustes¦Réglages¦Optionen¦Настройки¦设置¦設定
Credits¦Créditos¦Créditos¦Crédits¦Mitwirkende¦Авторы¦制作者¦クレジット
just now¦ahora¦agora¦à l'instant¦gerade eben¦только что¦刚刚¦たった今
{} min ago¦hace {} min¦há {} min¦il y a {} min¦vor {} Min.¦{} мин назад¦{} 分钟前¦{}分前
Game {}  ·  opened {}¦Juego {}  ·  abierto {}¦Jogo {}  ·  aberto {}¦Jeu {}  ·  ouvert {}¦Spiel {}  ·  geöffnet {}¦Игра {}  ·  открыта {}¦游戏 {}  ·  打开于 {}¦ゲーム{}  ·  起動 {}
Show¦Mostrar¦Mostrar¦Afficher¦Zeigen¦Показать¦显示¦表示
loaded¦cargado¦carregado¦chargé¦geladen¦загружено¦已加载¦読込済
Getting ready¦Preparando¦Preparando¦Préparation¦Wird vorbereitet¦Подготовка¦准备中¦準備中
{} games open, Yorune in {}¦{} juegos abiertos, Yorune en {}¦{} jogos abertos, Yorune em {}¦{} jeux ouverts, Yorune dans {}¦{} Spiele offen, Yorune in {}¦Игр открыто: {}, с Yorune: {}¦已打开 {} 个游戏，{} 个已加载¦ゲーム{}個起動中、読込済{}個
Yorune is running¦Yorune está activo¦Yorune está ativo¦Yorune est actif¦Yorune läuft¦Yorune работает¦Yorune 运行中¦Yorune 実行中
{} is open¦{} está abierto¦{} está aberto¦{} est ouvert¦{} ist offen¦{} запущен¦{} 已打开¦{} は起動中
{} is closed¦{} está cerrado¦{} está fechado¦{} est fermé¦{} ist geschlossen¦{} закрыт¦{} 未打开¦{} は停止中
Menu: {}¦Menú: {}¦Menu: {}¦Menu : {}¦Menü: {}¦Меню: {}¦菜单：{}¦メニュー: {}
{} cols¦{} col.¦{} col.¦{} col.¦{} Spalten¦колонок: {}¦{} 列¦{}列
{} favs¦{} favoritos¦{} favoritos¦{} favoris¦{} Favoriten¦избранных: {}¦{} 个收藏¦お気に入り{}
Change¦Cambiar¦Trocar¦Changer¦Ändern¦Сменить¦更换¦変更
Find one¦Buscar¦Procurar¦Chercher¦Suchen¦Найти¦查找¦探す
No build chosen¦Sin versión elegida¦Nenhuma versão escolhida¦Aucune version choisie¦Kein Build gewählt¦Сборка не выбрана¦未选择版本¦未選択
Pick a Yorune .dll to start¦Elige un .dll de Yorune¦Escolha um .dll do Yorune¦Choisissez un .dll Yorune¦Wähle eine Yorune-.dll¦Выберите .dll Yorune¦请选择 Yorune 的 .dll¦Yorune の .dll を選んでください
Cancel¦Cancelar¦Cancelar¦Annuler¦Abbrechen¦Отмена¦取消¦中止
Choose a DLL¦Elegir DLL¦Escolher DLL¦Choisir une DLL¦DLL wählen¦Выбрать DLL¦选择 DLL¦DLL を選ぶ
Loaded¦Cargado¦Carregado¦Chargé¦Geladen¦Загружено¦已加载¦読込済
Tick a game¦Marca un juego¦Marque um jogo¦Cochez un jeu¦Spiel auswählen¦Отметьте игру¦请勾选游戏¦ゲームを選択
Load into 1 game¦Cargar en 1 juego¦Carregar em 1 jogo¦Charger dans 1 jeu¦In 1 Spiel laden¦Загрузить в 1 игру¦加载到 1 个游戏¦1個に読み込む
Load into {} games¦Cargar en {} juegos¦Carregar em {} jogos¦Charger dans {} jeux¦In {} Spiele laden¦Загрузить в игр: {}¦加载到 {} 个游戏¦{}個に読み込む
Load into game¦Cargar en el juego¦Carregar no jogo¦Charger dans le jeu¦Ins Spiel laden¦Загрузить в игру¦加载到游戏¦ゲームに読み込む
Launch¦Iniciar¦Iniciar¦Lancer¦Starten¦Запустить¦启动¦起動
Open another Minecraft¦Abrir otro Minecraft¦Abrir outro Minecraft¦Ouvrir un autre Minecraft¦Weiteres Minecraft öffnen¦Открыть ещё один Minecraft¦再开一个 Minecraft¦Minecraft をもう一つ開く
Open Minecraft without Yorune¦Abrir Minecraft sin Yorune¦Abrir Minecraft sem Yorune¦Ouvrir Minecraft sans Yorune¦Minecraft ohne Yorune öffnen¦Открыть Minecraft без Yorune¦不带 Yorune 打开 Minecraft¦Yorune なしで開く
Ready¦Listo¦Pronto¦Prêt¦Bereit¦Готово¦就绪¦準備完了
Cancelling...¦Cancelando...¦Cancelando...¦Annulation...¦Wird abgebrochen...¦Отмена...¦正在取消...¦中止しています...
Cancelled¦Cancelado¦Cancelado¦Annulé¦Abgebrochen¦Отменено¦已取消¦中止しました
Preparing...¦Preparando...¦Preparando...¦Préparation...¦Vorbereiten...¦Подготовка...¦正在准备...¦準備しています...
No DLL selected¦No hay DLL elegida¦Nenhuma DLL escolhida¦Aucune DLL choisie¦Keine DLL gewählt¦DLL не выбрана¦未选择 DLL¦DLL が未選択です
Tick a game first¦Marca un juego primero¦Marque um jogo primeiro¦Cochez d'abord un jeu¦Erst ein Spiel auswählen¦Сначала отметьте игру¦请先勾选游戏¦先にゲームを選んでください
Checking UWP read access...¦Comprobando permisos...¦Verificando permissões...¦Vérification des droits...¦Zugriffsrechte prüfen...¦Проверка доступа...¦正在检查读取权限...¦権限を確認中...
Launching Minecraft...¦Abriendo Minecraft...¦Abrindo Minecraft...¦Lancement de Minecraft...¦Minecraft wird gestartet...¦Запуск Minecraft...¦正在启动 Minecraft...¦Minecraft を起動中...
Waiting for Minecraft process...¦Esperando a Minecraft...¦Aguardando o Minecraft...¦En attente de Minecraft...¦Warten auf Minecraft...¦Ожидание Minecraft...¦正在等待 Minecraft...¦Minecraft を待っています...
Waiting for Minecraft to open...¦Esperando a que abra Minecraft...¦Aguardando o Minecraft abrir...¦Ouverture de Minecraft...¦Warten, bis Minecraft öffnet...¦Ждём открытия Minecraft...¦等待 Minecraft 打开...¦画面の表示を待っています...
Letting the game settle...¦Esperando al juego...¦Esperando o jogo...¦Le jeu se prépare...¦Spiel wird bereit...¦Даём игре загрузиться...¦等待游戏就绪...¦ゲームの準備を待っています...
Loading {}...¦Cargando {}...¦Carregando {}...¦Chargement de {}...¦{} wird geladen...¦Загрузка {}...¦正在加载 {}...¦{} を読み込み中...
In the game, starting up...¦En el juego, iniciando...¦No jogo, iniciando...¦Dans le jeu, démarrage...¦Im Spiel, startet...¦В игре, запуск...¦已进入游戏，正在启动...¦ゲーム内で起動中...
Game wasn't ready, trying again...¦El juego no estaba listo, reintentando...¦Jogo não estava pronto, tentando de novo...¦Jeu pas prêt, nouvel essai...¦Spiel nicht bereit, neuer Versuch...¦Игра не готова, повтор...¦游戏未就绪，重试中...¦準備できていないため再試行中...
Minecraft is not running¦Minecraft no está abierto¦O Minecraft não está aberto¦Minecraft n'est pas lancé¦Minecraft läuft nicht¦Minecraft не запущен¦Minecraft 未运行¦Minecraft が起動していません
Timed out waiting for Minecraft.Windows.exe¦Minecraft tardó demasiado en abrir¦O Minecraft demorou demais¦Minecraft a mis trop de temps¦Zeitüberschreitung beim Warten auf Minecraft¦Minecraft не открылся вовремя¦等待 Minecraft 超时¦Minecraft の起動がタイムアウトしました
{} is already loaded (PID {})¦{} ya está cargado (PID {})¦{} já está carregado (PID {})¦{} est déjà chargé (PID {})¦{} ist bereits geladen (PID {})¦{} уже загружен (PID {})¦{} 已加载（PID {}）¦{} は読込済みです（PID {}）
{} is running¦{} está activo¦{} está ativo¦{} est actif¦{} läuft¦{} работает¦{} 运行中¦{} 実行中
{} is running in {} games¦{} está activo en {} juegos¦{} está ativo em {} jogos¦{} est actif dans {} jeux¦{} läuft in {} Spielen¦{} работает в играх: {}¦{} 已在 {} 个游戏中运行¦{} は{}個のゲームで実行中
Minecraft closed before the client could start¦Minecraft se cerró antes de iniciar el cliente¦O Minecraft fechou antes de o cliente iniciar¦Minecraft s'est fermé avant le démarrage¦Minecraft wurde vor dem Start beendet¦Minecraft закрылся до запуска клиента¦客户端启动前 Minecraft 已关闭¦起動前に Minecraft が終了しました
It's in the game but never finished starting. Check Logs¦Está en el juego pero no terminó de iniciar. Mira los registros¦Está no jogo mas não terminou de iniciar. Veja os registros¦Chargé mais jamais démarré. Voir les journaux¦Im Spiel, aber nie fertig gestartet. Siehe Protokolle¦Клиент в игре, но не запустился. См. логи¦已进入游戏但未能启动完成，请查看日志¦起動が完了しません。ログを確認してください
The client quit {} times while starting. Check Logs¦El cliente se cerró {} veces al iniciar. Mira los registros¦O cliente fechou {} vezes ao iniciar. Veja os registros¦Le client s'est fermé {} fois. Voir les journaux¦Der Client brach {}-mal ab. Siehe Protokolle¦Клиент закрылся раз при запуске: {}. См. логи¦客户端启动时退出 {} 次，请查看日志¦起動中に{}回終了しました。ログを確認してください
This file is damaged or isn't a client¦El archivo está dañado o no es un cliente¦Arquivo danificado ou não é um cliente¦Fichier abîmé ou pas un client¦Datei beschädigt oder kein Client¦Файл повреждён или это не клиент¦文件已损坏或不是客户端¦ファイルが壊れているか対象外です
Made for your Minecraft, {}¦Hecho para tu Minecraft, {}¦Feito para seu Minecraft, {}¦Fait pour votre Minecraft, {}¦Passt zu deinem Minecraft, {}¦Для вашего Minecraft, {}¦适用于你的 Minecraft {}¦お使いの Minecraft {} 用です
Made for {}, but you have {}¦Es para {}, pero tienes {}¦Feito para {}, mas você tem {}¦Fait pour {}, mais vous avez {}¦Für {}, du hast aber {}¦Для {}, а у вас {}¦适用于 {}，但你的是 {}¦{} 用ですが、お使いは {} です
Original file, not patched for your Minecraft¦Archivo original, sin adaptar a tu Minecraft¦Arquivo original, não adaptado ao seu Minecraft¦Fichier d'origine, non adapté¦Originaldatei, nicht angepasst¦Исходный файл без адаптации¦原始文件，未适配你的版本¦元のファイル（未対応）
Checking your Minecraft version...¦Comprobando tu versión...¦Verificando sua versão...¦Vérification de la version...¦Version wird geprüft...¦Проверка версии...¦正在检查版本...¦バージョン確認中...
Minecraft doesn't seem to be installed¦Parece que Minecraft no está instalado¦O Minecraft não parece instalado¦Minecraft ne semble pas installé¦Minecraft scheint nicht installiert¦Похоже, Minecraft не установлен¦似乎未安装 Minecraft¦Minecraft が見つかりません
Can't tell which Minecraft this is for¦No se sabe para qué versión es¦Não dá para saber a versão¦Version visée inconnue¦Zielversion unbekannt¦Неизвестно, для какой версии¦无法判断适用版本¦対応バージョン不明
{} found¦{} encontrados¦{} encontrados¦{} trouvés¦{} gefunden¦найдено: {}¦找到 {} 个¦{}件
Refresh¦Actualizar¦Atualizar¦Actualiser¦Neu laden¦Обновить¦刷新¦更新
Add folder¦Añadir carpeta¦Adicionar pasta¦Ajouter un dossier¦Ordner hinzufügen¦Добавить папку¦添加文件夹¦フォルダ追加
Add DLL¦Añadir DLL¦Adicionar DLL¦Ajouter une DLL¦DLL hinzufügen¦Добавить DLL¦添加 DLL¦DLL 追加
No builds here yet. Add a DLL, or a folder that has one.¦Aún no hay versiones. Añade una DLL o una carpeta.¦Nada por aqui. Adicione uma DLL ou uma pasta.¦Aucune version. Ajoutez une DLL ou un dossier.¦Noch nichts da. Füge eine DLL oder einen Ordner hinzu.¦Пока пусто. Добавьте DLL или папку.¦还没有版本，请添加 DLL 或文件夹。¦まだありません。DLL かフォルダを追加してください。
Show file¦Ver archivo¦Ver arquivo¦Voir le fichier¦Datei zeigen¦Показать файл¦查看文件¦ファイルを表示
WATCHED FOLDERS¦CARPETAS VIGILADAS¦PASTAS MONITORADAS¦DOSSIERS SURVEILLÉS¦ÜBERWACHTE ORDNER¦ПАПКИ ПОИСКА¦监视的文件夹¦監視フォルダ
In-game menu¦Menú del juego¦Menu do jogo¦Menu en jeu¦Menü im Spiel¦Меню в игре¦游戏内菜单¦ゲーム内メニュー
Classic ignores theme¦El clásico ignora el tema¦O clássico ignora o tema¦Le classique ignore le thème¦Klassisch ignoriert das Design¦Классика игнорирует тему¦经典菜单不使用主题¦クラシックはテーマ非対応
Save to game¦Guardar en el juego¦Salvar no jogo¦Envoyer au jeu¦Ins Spiel speichern¦Сохранить в игру¦保存到游戏¦ゲームに保存
Saved at {}¦Guardado a las {}¦Salvo às {}¦Enregistré à {}¦Gespeichert um {}¦Сохранено в {}¦已于 {} 保存¦{} に保存
Undo¦Deshacer¦Desfazer¦Annuler¦Rückgängig¦Отменить¦撤销¦元に戻す
Reverted at {}¦Revertido a las {}¦Revertido às {}¦Rétabli à {}¦Zurückgesetzt um {}¦Возвращено в {}¦已于 {} 还原¦{} に復元
Back to saved style¦Estilo guardado restaurado¦Voltou ao estilo salvo¦Style enregistré rétabli¦Gespeicherter Stil wiederhergestellt¦Возврат к сохранённому¦已恢复保存的样式¦保存済みに戻しました
Defaults¦Por defecto¦Padrão¦Par défaut¦Standard¦По умолчанию¦默认¦初期値
Reset & synced {}¦Restablecido y sincronizado {}¦Redefinido e sincronizado {}¦Réinitialisé et synchronisé {}¦Zurückgesetzt und übertragen {}¦Сброшено и применено {}¦已重置并同步 {}¦リセットして反映 {}
Defaults, click Save to apply¦Valores por defecto, pulsa Guardar¦Padrão, clique em Salvar¦Par défaut, cliquez sur Envoyer¦Standardwerte, zum Übernehmen speichern¦По умолчанию, нажмите Сохранить¦默认值，点击保存应用¦初期値です。保存で反映
Synced with game¦Sincronizado con el juego¦Sincronizado com o jogo¦Synchronisé avec le jeu¦Mit dem Spiel synchron¦Синхронизировано с игрой¦已与游戏同步¦ゲームと同期済み
Defaults, not saved yet¦Por defecto, sin guardar¦Padrão, ainda não salvo¦Par défaut, non enregistré¦Standard, noch nicht gespeichert¦По умолчанию, не сохранено¦默认值，尚未保存¦初期値（未保存）
Live¦En vivo¦Ao vivo¦En direct¦Live¦Сразу¦实时¦即時
Edits the in-game ClickGUI & main-menu panel (launcher colors are in Settings).¦Cambia el menú del juego (los colores del launcher están en Ajustes).¦Edita o menu do jogo (as cores do launcher ficam em Ajustes).¦Modifie le menu en jeu (les couleurs du lanceur sont dans Réglages).¦Ändert das Menü im Spiel (Launcher-Farben unter Optionen).¦Меняет меню в игре (цвета лаунчера — в настройках).¦修改游戏内菜单（启动器颜色在“设置”中）。¦ゲーム内メニューの変更（ランチャーの色は設定で）。
PRESETS¦PRESETS¦PRESETS¦PRÉRÉGLAGES¦VORLAGEN¦ПРЕСЕТЫ¦预设¦プリセット
EXTRA PALETTES¦MÁS PALETAS¦MAIS PALETAS¦AUTRES PALETTES¦WEITERE FARBEN¦ДОП. ПАЛИТРЫ¦更多配色¦追加パレット
Reset win pos¦Recentrar ventana¦Recentralizar¦Recentrer¦Position zurück¦Сбросить позицию¦重置窗口位置¦位置をリセット
LAYOUT¦DISEÑO¦LAYOUT¦DISPOSITION¦LAYOUT¦МАКЕТ¦布局¦レイアウト
Menu¦Menú¦Menu¦Menu¦Menü¦Меню¦菜单¦メニュー
Classic¦Clásico¦Clássico¦Classique¦Klassisch¦Классика¦经典¦クラシック
Sidebar¦Lateral¦Lateral¦Latéral¦Leiste¦Панель¦侧栏¦サイドバー
Look¦Aspecto¦Visual¦Aspect¦Optik¦Вид¦外观¦見た目
Tabs on¦Pestañas¦Abas¦Onglets¦Reiter¦Вкладки¦标签位置¦タブ位置
Left¦Izq.¦Esq.¦Gauche¦Links¦Слева¦左¦左
Right¦Der.¦Dir.¦Droite¦Rechts¦Справа¦右¦右
Columns¦Columnas¦Colunas¦Colonnes¦Spalten¦Колонки¦列数¦列数
Density¦Densidad¦Densidade¦Densité¦Dichte¦Плотность¦密度¦密度
Cozy¦Amplio¦Amplo¦Aéré¦Locker¦Свободно¦宽松¦ゆったり
Compact¦Compacto¦Compacto¦Compact¦Kompakt¦Плотно¦紧凑¦コンパクト
Inspector¦Panel¦Painel¦Panneau¦Inspektor¦Инспектор¦检查器¦詳細
Inline¦En línea¦Na linha¦En ligne¦Inline¦В списке¦内嵌¦インライン
SHAPE & EFFECTS¦FORMAS Y EFECTOS¦FORMAS E EFEITOS¦FORMES ET EFFETS¦FORMEN & EFFEKTE¦ФОРМА И ЭФФЕКТЫ¦形状与效果¦形と効果
Font¦Letra¦Fonte¦Police¦Schrift¦Шрифт¦字体¦字体
Pixel¦Píxel¦Pixel¦Pixel¦Pixel¦Пиксель¦像素¦ドット
Smooth¦Suave¦Suave¦Lisse¦Glatt¦Гладкий¦平滑¦なめらか
Plain¦Simple¦Simples¦Simple¦Schlicht¦Простой¦朴素¦標準
Corners¦Esquinas¦Cantos¦Coins¦Ecken¦Углы¦圆角¦角
Round¦Redondo¦Redondo¦Rond¦Rund¦Круглые¦圆¦丸
Soft¦Suave¦Suave¦Doux¦Weich¦Мягкие¦柔和¦やわ
Sharp¦Recto¦Reto¦Droit¦Eckig¦Острые¦直角¦直角
Toggles¦Interruptores¦Chaves¦Bascules¦Schalter¦Тумблеры¦开关样式¦スイッチ
Switch¦Palanca¦Chave¦Bascule¦Schalter¦Тумблер¦开关¦切替
Dot¦Punto¦Ponto¦Point¦Punkt¦Точка¦圆点¦点
Border¦Borde¦Borda¦Contour¦Rand¦Контур¦边框¦枠
Accent¦Acento¦Destaque¦Accent¦Akzent¦Акцент¦强调色¦アクセント
Outline¦Línea¦Linha¦Ligne¦Linie¦Линия¦线条¦線
None¦Ninguno¦Nenhum¦Aucun¦Kein¦Нет¦无¦なし
Accent fx¦Efecto¦Efeito¦Effet¦Effekt¦Эффект¦效果¦効果
Solid¦Sólido¦Sólido¦Uni¦Voll¦Сплошной¦纯色¦単色
Grad¦Degrad.¦Degradê¦Dégradé¦Verlauf¦Градиент¦渐变¦グラデ
Wave¦Onda¦Onda¦Vague¦Welle¦Волна¦波浪¦波
COLORS¦COLORES¦CORES¦COULEURS¦FARBEN¦ЦВЕТА¦颜色¦色
Copy¦Copiar¦Copiar¦Copier¦Kopieren¦Копировать¦复制¦コピー
Match launcher¦Igualar al launcher¦Igualar ao launcher¦Comme le lanceur¦Wie im Launcher¦Как в лаунчере¦与启动器一致¦ランチャーに合わせる
Base bg¦Fondo¦Fundo¦Fond¦Grund¦Фон¦底色¦背景色
(paper)¦(papel)¦(papel)¦(papier)¦(Papier)¦(бумага)¦（纸色）¦（紙色）
(dark)¦(oscuro)¦(escuro)¦(sombre)¦(dunkel)¦(тёмный)¦（深色）¦（暗色）
SIZING¦TAMAÑOS¦TAMANHOS¦TAILLES¦GRÖSSEN¦РАЗМЕРЫ¦尺寸¦サイズ
Opacity¦Opacidad¦Opacidade¦Opacité¦Deckkraft¦Непрозрачность¦不透明度¦不透明度
Dim game¦Oscurecer¦Escurecer¦Assombrir¦Abdunkeln¦Затемнение¦游戏变暗¦背景の暗さ
Tab width¦Ancho pestaña¦Largura da aba¦Largeur onglets¦Reiterbreite¦Ширина вкладок¦标签宽度¦タブ幅
Text size¦Tamaño texto¦Tam. do texto¦Taille texte¦Textgröße¦Размер текста¦文字大小¦文字サイズ
DETAILS & TOGGLES¦DETALLES¦DETALHES¦DÉTAILS¦DETAILS¦ДЕТАЛИ¦细节开关¦詳細設定
Tooltips¦Ayudas¦Dicas¦Infobulles¦Tooltips¦Подсказки¦提示¦ヒント
Keybinds¦Teclas¦Teclas¦Touches¦Tasten¦Клавиши¦按键¦キー
Tab counts¦Contadores¦Contadores¦Compteurs¦Anzahlen¦Счётчики¦数量¦件数
Search bar¦Buscador¦Busca¦Recherche¦Suchleiste¦Поиск¦搜索栏¦検索バー
Search all¦Buscar todo¦Busca geral¦Tout chercher¦Überall suchen¦Искать везде¦全局搜索¦全体検索
Animations¦Animaciones¦Animações¦Animations¦Animationen¦Анимации¦动画¦アニメ
Mascot¦Mascota¦Mascote¦Mascotte¦Maskottchen¦Маскот¦看板娘¦マスコット
Title screen¦Portada¦Tela inicial¦Écran-titre¦Titelbildschirm¦Заставка¦标题画面¦タイトル画面
Live synced {}¦Aplicado {}¦Aplicado {}¦Appliqué {}¦Übertragen {}¦Применено {}¦已同步 {}¦反映 {}
Not saved yet - click Save to game¦Sin guardar: pulsa Guardar en el juego¦Não salvo: clique em Salvar no jogo¦Non envoyé : cliquez sur Envoyer au jeu¦Nicht gespeichert: Ins Spiel speichern¦Не сохранено: нажмите «Сохранить в игру»¦尚未保存，请点击保存到游戏¦未保存です。ゲームに保存を押してください
Game¦Juego¦Jogo¦Jeu¦Spiel¦Игра¦游戏¦ゲーム
Launcher¦Launcher¦Launcher¦Lanceur¦Launcher¦Лаунчер¦启动器¦ランチャー
{} lines¦{} líneas¦{} linhas¦{} lignes¦{} Zeilen¦строк: {}¦{} 行¦{}行
Open file¦Abrir archivo¦Abrir arquivo¦Ouvrir le fichier¦Datei öffnen¦Открыть файл¦打开文件¦ファイルを開く
Clear¦Borrar¦Limpar¦Effacer¦Leeren¦Очистить¦清除¦消去
Filter¦Filtro¦Filtro¦Filtre¦Filter¦Фильтр¦筛选¦絞り込み
Type to filter log lines...¦Escribe para filtrar...¦Digite para filtrar...¦Tapez pour filtrer...¦Zum Filtern tippen...¦Введите для фильтра...¦输入以筛选日志...¦入力して絞り込み...
Everything¦Todo¦Tudo¦Tout¦Alles¦Всё¦全部¦すべて
Problems only¦Solo problemas¦Só problemas¦Problèmes seuls¦Nur Probleme¦Только проблемы¦仅问题¦問題のみ
Details¦Detalles¦Detalhes¦Détails¦Details¦Подробно¦详细¦詳細
Problems: {}¦Problemas: {}¦Problemas: {}¦Problèmes : {}¦Probleme: {}¦Проблем: {}¦问题：{}¦問題：{}
Open folder¦Abrir carpeta¦Abrir pasta¦Ouvrir le dossier¦Ordner öffnen¦Открыть папку¦打开文件夹¦フォルダーを開く
Save report¦Guardar informe¦Salvar relatório¦Enregistrer le rapport¦Bericht speichern¦Сохранить отчёт¦保存报告¦レポートを保存
Report saved¦Informe guardado¦Relatório salvo¦Rapport enregistré¦Bericht gespeichert¦Отчёт сохранён¦报告已保存¦レポートを保存しました
Could not save it¦No se pudo guardar¦Não foi possível salvar¦Échec de l'enregistrement¦Konnte nicht speichern¦Не удалось сохранить¦无法保存¦保存できませんでした
Everything needed to find a problem, in one file. Nothing is sent.¦Todo lo necesario para encontrar un problema, en un archivo. No se envía nada.¦Tudo para encontrar um problema, em um arquivo. Nada é enviado.¦Tout pour trouver un problème, dans un fichier. Rien n'est envoyé.¦Alles, um ein Problem zu finden, in einer Datei. Nichts wird gesendet.¦Всё для поиска проблемы в одном файле. Ничего не отправляется.¦查找问题所需的一切都在一个文件中，不会发送任何内容。¦問題を調べるための情報を1つのファイルに。送信はされません。
No matching log lines.¦No hay líneas que coincidan.¦Nenhuma linha encontrada.¦Aucune ligne trouvée.¦Keine passenden Zeilen.¦Подходящих строк нет.¦没有匹配的日志。¦該当する行はありません。
LAUNCHER THEME¦TEMA DEL LAUNCHER¦TEMA DO LAUNCHER¦THÈME DU LANCEUR¦LAUNCHER-DESIGN¦ТЕМА ЛАУНЧЕРА¦启动器主题¦ランチャーのテーマ
Custom accent¦Color propio¦Cor própria¦Couleur perso¦Eigene Farbe¦Свой цвет¦自定义强调色¦好きな色
Override the active launcher theme's accent color¦Cambia el color del tema actual¦Troca a cor do tema atual¦Remplace la couleur du thème¦Ersetzt die Farbe des Designs¦Заменяет акцентный цвет темы¦替换当前主题的强调色¦テーマの色を置き換えます
Reset¦Restablecer¦Redefinir¦Réinitialiser¦Zurücksetzen¦Сброс¦重置¦戻す
Halftone shading¦Trama de puntos¦Retícula¦Trame à points¦Rasterpunkte¦Растровые точки¦网点阴影¦網点
Manga dot pattern behind the mascot¦Puntos de manga tras la mascota¦Pontos de mangá atrás da mascote¦Trame manga derrière la mascotte¦Manga-Raster hinter dem Maskottchen¦Манга-точки за маскотом¦看板娘背后的漫画网点¦マスコット背景の漫画風の点
Launcher corners¦Esquinas¦Cantos¦Coins¦Ecken¦Углы окна¦圆角样式¦角の形
Corner roundness across cards, pills and buttons¦Redondez de tarjetas y botones¦Arredondamento de cartões e botões¦Arrondi des cartes et boutons¦Rundung von Karten und Knöpfen¦Скругление карточек и кнопок¦卡片和按钮的圆角¦カードやボタンの丸み
Border weight¦Grosor del borde¦Espessura da borda¦Épaisseur des traits¦Rahmenstärke¦Толщина рамок¦边框粗细¦線の太さ
Ink stroke thickness on cards and the window frame¦Grosor de las líneas de tinta¦Espessura dos traços de tinta¦Épaisseur du trait d'encre¦Stärke der Tintenlinien¦Толщина чернильных линий¦卡片和窗口的描边粗细¦カードと窓枠の線の太さ
Thin¦Fino¦Fino¦Fin¦Dünn¦Тонкая¦细¦細
Normal¦Normal¦Normal¦Normal¦Normal¦Обычная¦标准¦中
Bold¦Grueso¦Grosso¦Épais¦Dick¦Жирная¦粗¦太
MASCOT¦MASCOTA¦MASCOTE¦MASCOTTE¦MASKOTTCHEN¦МАСКОТ¦看板娘¦マスコット
Blinking, breathing, hover hops, click bounces and reactions¦Parpadeo, respiración, saltos y reacciones¦Piscar, respirar, pulos e reações¦Clignements, respiration, bonds et réactions¦Blinzeln, Atmen, Hüpfer und Reaktionen¦Моргание, дыхание, прыжки и реакции¦眨眼、呼吸、跳动和反应¦まばたき、呼吸、跳ねる反応
Sparkles¦Destellos¦Brilhos¦Étincelles¦Funkeln¦Искры¦闪光¦キラキラ
Ink-outlined sparkle ticks when clicked or after loading¦Destellos al pulsar o al cargar¦Brilhos ao clicar ou carregar¦Étincelles au clic ou au chargement¦Funkeln beim Klicken und nach dem Laden¦Искры при клике и загрузке¦点击或加载后出现闪光¦クリックや読込後に光ります
Cursor lean¦Seguir el cursor¦Seguir o cursor¦Suivre le curseur¦Zum Mauszeiger neigen¦Наклон к курсору¦跟随光标¦カーソル追従
Subtle parallax tilt toward the mouse pointer¦Se inclina un poco hacia el ratón¦Inclina-se de leve para o mouse¦Penche légèrement vers la souris¦Neigt sich leicht zur Maus¦Слегка наклоняется к мыши¦向鼠标方向轻微倾斜¦マウスの方へ少し傾きます
LAUNCHING¦INICIO¦INICIALIZAÇÃO¦LANCEMENT¦START¦ЗАПУСК¦启动设置¦起動設定
Launch by itself¦Iniciar solo¦Iniciar sozinho¦Lancer tout seul¦Automatisch starten¦Запускать самому¦自动启动¦自動で起動
Starts Minecraft and loads Yorune when versions match¦Abre Minecraft y carga Yorune si coincide la versión¦Abre o Minecraft e carrega o Yorune se a versão bater¦Lance Minecraft et charge Yorune si la version convient¦Startet Minecraft und lädt Yorune bei passender Version¦Запускает Minecraft и Yorune, если версии совпадают¦版本匹配时启动游戏并加载 Yorune¦バージョンが合えば自動で読み込みます
Close after loading¦Cerrar al cargar¦Fechar após carregar¦Fermer après chargement¦Nach dem Laden schließen¦Закрывать после загрузки¦加载后关闭¦読込後に閉じる
Shuts this window once Yorune is in the game¦Cierra esta ventana cuando Yorune está en el juego¦Fecha a janela quando o Yorune estiver no jogo¦Ferme cette fenêtre une fois Yorune en jeu¦Schließt das Fenster, sobald Yorune läuft¦Закрывает окно, когда Yorune в игре¦Yorune 进入游戏后关闭此窗口¦ゲームに入ったら閉じます
Let Minecraft read the file¦Permitir a Minecraft leer el archivo¦Permitir que o Minecraft leia o arquivo¦Autoriser Minecraft à lire le fichier¦Minecraft die Datei lesen lassen¦Дать Minecraft доступ к файлу¦允许 Minecraft 读取文件¦Minecraft に読み取りを許可
Required so Minecraft UWP can load the DLL¦Necesario para que cargue la DLL¦Necessário para carregar a DLL¦Nécessaire pour charger la DLL¦Nötig, damit die DLL geladen wird¦Нужно для загрузки DLL¦加载 DLL 所必需¦DLL の読み込みに必要です
Wait before loading¦Esperar antes de cargar¦Esperar antes de carregar¦Attendre avant de charger¦Vor dem Laden warten¦Пауза перед загрузкой¦加载前等待¦読込前の待ち時間
Extra pause after the game window appears¦Pausa tras aparecer el juego¦Pausa depois que o jogo aparece¦Pause après l'apparition du jeu¦Pause nach Erscheinen des Spiels¦Пауза после появления окна игры¦游戏窗口出现后的额外等待¦画面が出てからの追加の待ち
Open data folder¦Abrir carpeta de datos¦Abrir pasta de dados¦Ouvrir le dossier¦Datenordner öffnen¦Открыть папку данных¦打开数据文件夹¦データフォルダを開く
Open configs¦Abrir configuraciones¦Abrir configurações¦Ouvrir les configs¦Konfigurationen öffnen¦Открыть конфиги¦打开配置¦設定ファイルを開く
Reset launcher prefs¦Restablecer launcher¦Redefinir launcher¦Réinitialiser le lanceur¦Launcher zurücksetzen¦Сбросить лаунчер¦重置启动器设置¦ランチャーを初期化
LANGUAGE¦IDIOMA¦IDIOMA¦LANGUE¦SPRACHE¦ЯЗЫК¦语言¦言語
Changes the launcher and the in-game menu¦Cambia el launcher y el menú del juego¦Muda o launcher e o menu do jogo¦Change le lanceur et le menu en jeu¦Ändert Launcher und Menü im Spiel¦Меняет лаунчер и меню в игре¦同时更改启动器和游戏菜单¦ランチャーとゲーム内の両方が変わります
Show welcome screen¦Ver la bienvenida¦Ver boas-vindas¦Revoir l'accueil¦Begrüßung anzeigen¦Показать приветствие¦显示欢迎界面¦ようこそ画面を表示
ORIGINAL CLIENT¦CLIENTE ORIGINAL¦CLIENTE ORIGINAL¦CLIENT D'ORIGINE¦ORIGINAL-CLIENT¦ИСХОДНЫЙ КЛИЕНТ¦原版客户端¦元のクライアント
FOUNDATION & HOOKS¦BASE Y HOOKS¦BASE E HOOKS¦BASE ET HOOKS¦GRUNDLAGE & HOOKS¦ОСНОВА И ХУКИ¦基础与挂钩¦土台とフック
LIBRARIES¦BIBLIOTECAS¦BIBLIOTECAS¦BIBLIOTHÈQUES¦BIBLIOTHEKEN¦БИБЛИОТЕКИ¦程序库¦ライブラリ
MASCOT & LICENSE¦MASCOTA Y LICENCIA¦MASCOTE E LICENÇA¦MASCOTTE ET LICENCE¦MASKOTTCHEN & LIZENZ¦МАСКОТ И ЛИЦЕНЗИЯ¦看板娘与许可¦マスコットとライセンス
ACTIVE PALETTE¦PALETA ACTUAL¦PALETA ATUAL¦PALETTE ACTIVE¦AKTIVE FARBEN¦ТЕКУЩАЯ ПАЛИТРА¦当前配色¦使用中の配色
Paper¦Papel¦Papel¦Papier¦Papier¦Бумага¦纸面¦紙
Card¦Tarjeta¦Cartão¦Carte¦Karte¦Карточка¦卡片¦カード
Ink¦Tinta¦Tinta¦Encre¦Tinte¦Чернила¦墨色¦インク
Welcome!¦¡Hola!¦Boas-vindas!¦Bienvenue !¦Willkommen!¦Привет!¦欢迎！¦ようこそ！
Pick your language¦Elige tu idioma¦Escolha seu idioma¦Choisissez votre langue¦Wähle deine Sprache¦Выберите язык¦选择语言¦言語を選んでください
Press Launch to open Minecraft¦Pulsa Iniciar para abrir Minecraft¦Clique em Iniciar para abrir o Minecraft¦Cliquez sur Lancer pour ouvrir Minecraft¦Klicke auf Starten, um Minecraft zu öffnen¦Нажмите «Запустить», чтобы открыть Minecraft¦点击“启动”打开 Minecraft¦「起動」で Minecraft を開きます
Yorune loads into the game by itself.¦Yorune se carga solo en el juego.¦O Yorune entra no jogo sozinho.¦Yorune se charge tout seul.¦Yorune lädt sich selbst ins Spiel.¦Yorune сам загрузится в игру.¦Yorune 会自动加载到游戏中。¦Yorune は自動で読み込まれます。
Open the menu in game¦Abre el menú en el juego¦Abra o menu no jogo¦Ouvrez le menu en jeu¦Menü im Spiel öffnen¦Откройте меню в игре¦在游戏中打开菜单¦ゲーム内でメニューを開く
Press Insert to open or close it.¦Pulsa Insert para abrirlo o cerrarlo.¦Aperte Insert para abrir ou fechar.¦Touche Inser pour l'ouvrir ou le fermer.¦Mit Einfg öffnen oder schließen.¦Клавиша Insert открывает и закрывает.¦按 Insert 键打开或关闭。¦Insert キーで開閉します。
Make it yours¦Hazlo tuyo¦Deixe do seu jeito¦Personnalisez-le¦Mach es zu deinem¦Настройте под себя¦打造你的风格¦自分好みに
Colours and layout are under Menu style.¦Colores y diseño, en Estilo del menú.¦Cores e layout ficam em Estilo do menu.¦Couleurs et disposition dans Style du menu.¦Farben und Layout unter Menüstil.¦Цвета и макет — в «Стиль меню».¦颜色和布局在“菜单样式”中。¦色と配置は「メニュー外観」で。
Modern¦Moderno¦Moderno¦Moderne¦Modern¦Модерн¦现代¦モダン
{}s ago¦hace {} s¦há {} s¦il y a {} s¦vor {} s¦{} с назад¦{} 秒前¦{}秒前
{}m ago¦hace {} min¦há {} min¦il y a {} min¦vor {} Min.¦{} мин назад¦{} 分钟前¦{}分前
{}h ago¦hace {} h¦há {} h¦il y a {} h¦vor {} Std.¦{} ч назад¦{} 小时前¦{}時間前
{}d ago¦hace {} d¦há {} d¦il y a {} j¦vor {} T.¦{} дн назад¦{} 天前¦{}日前
Updated by Strayings¦Actualizado por Strayings¦Atualizado por Strayings¦Mis à jour par Strayings¦Aktualisiert von Strayings¦Обновил Strayings¦由 Strayings 更新¦更新: Strayings
Built on Horion, with libhat by Brady¦Basado en Horion, con libhat de Brady¦Feito sobre o Horion, com libhat de Brady¦Basé sur Horion, avec libhat de Brady¦Baut auf Horion auf, mit libhat von Brady¦На основе Horion, с libhat от Brady¦基于 Horion，使用 Brady 的 libhat¦Horion ベース、libhat は Brady 作
Sidebar ClickGUI, Yorune print theme & native Rust launcher¦Menú lateral, tema impreso Yorune y launcher en Rust¦Menu lateral, tema impresso Yorune e launcher em Rust¦Menu latéral, thème imprimé Yorune et lanceur en Rust¦Seitenmenü, Yorune-Drucklook und Launcher in Rust¦Боковое меню, печатная тема Yorune и лаунчер на Rust¦侧边栏菜单、Yorune 印刷主题与 Rust 启动器¦サイドバーメニュー、Yorune 印刷テーマ、Rust 製ランチャー
Single-binary launcher with embedded sprites & zero external assets¦Un solo archivo, con los dibujos dentro¦Um único arquivo, com os desenhos embutidos¦Un seul fichier, images intégrées¦Eine einzige Datei mit eingebauten Grafiken¦Один файл со встроенными картинками¦单个程序文件，图片全部内置¦画像を内蔵した単一ファイル
Yorune catgirl mascot (classic sweater & Minecraft hoodie)¦La mascota Yorune (suéter clásico y sudadera Minecraft)¦A mascote Yorune (suéter clássico e moletom Minecraft)¦La mascotte Yorune (pull classique et sweat Minecraft)¦Maskottchen Yorune (Pullover und Minecraft-Hoodie)¦Маскот Yorune (свитер и худи Minecraft)¦Yorune 猫娘（经典毛衣与 Minecraft 卫衣）¦猫耳マスコット Yorune（セーターと Minecraft パーカー）
Click her on Play or Credits to interact  |  Licensed CC BY-NC 4.0¦Haz clic en ella en Jugar o Créditos  |  Licencia CC BY-NC 4.0¦Clique nela em Jogar ou Créditos  |  Licença CC BY-NC 4.0¦Cliquez sur elle (Jouer ou Crédits)  |  Licence CC BY-NC 4.0¦In Spielen oder Mitwirkende anklicken  |  CC BY-NC 4.0¦Нажмите на неё в «Играть» или «Авторы»  |  CC BY-NC 4.0¦在“开始”或“制作者”页点击她  |  CC BY-NC 4.0¦プレイかクレジットでクリックできます  |  CC BY-NC 4.0
Update for {}¦Actualizar a {}¦Atualizar para {}¦Mettre à jour pour {}¦Für {} aktualisieren¦Обновить для {}¦更新到 {}¦{} 用に更新
Check offsets¦Comprobar¦Verificar¦Vérifier¦Prüfen¦Проверить¦检查¦確認する
Updating Yorune¦Actualizando Yorune¦Atualizando o Yorune¦Mise à jour de Yorune¦Yorune wird aktualisiert¦Обновление Yorune¦正在更新 Yorune¦Yorune を更新中
For Minecraft {}¦Para Minecraft {}¦Para o Minecraft {}¦Pour Minecraft {}¦Für Minecraft {}¦Для Minecraft {}¦适用于 Minecraft {}¦Minecraft {} 用
Opening the game file¦Abriendo el juego¦Abrindo o jogo¦Ouverture du jeu¦Spieldatei wird geöffnet¦Открываю файл игры¦正在打开游戏文件¦ゲームを開いています
Finding what moved¦Buscando lo que cambió¦Procurando o que mudou¦Recherche des changements¦Suche, was sich verschoben hat¦Ищу, что сдвинулось¦正在查找变动¦変わった場所を探しています
Building your client¦Creando tu cliente¦Montando seu cliente¦Création de votre client¦Dein Client wird gebaut¦Собираю клиент¦正在生成客户端¦クライアントを作っています
About {} s left¦Quedan unos {} s¦Faltam uns {} s¦Encore {} s environ¦Noch etwa {} s¦Осталось около {} с¦大约还剩 {} 秒¦残り約{}秒
Almost done¦Casi listo¦Quase pronto¦Presque fini¦Fast fertig¦Почти готово¦即将完成¦もうすぐ完了
Working out the time...¦Calculando el tiempo...¦Calculando o tempo...¦Calcul du temps...¦Zeit wird berechnet...¦Считаю время...¦正在估算时间...¦時間を計算中...
Ready for Minecraft {}¦Listo para Minecraft {}¦Pronto para o Minecraft {}¦Prêt pour Minecraft {}¦Bereit für Minecraft {}¦Готово для Minecraft {}¦已适配 Minecraft {}¦Minecraft {} に対応しました
Everything still fits¦Todo sigue encajando¦Tudo ainda encaixa¦Tout correspond encore¦Alles passt noch¦Всё подходит¦一切仍然匹配¦すべて一致しています
Your client is already right for Minecraft {}.¦Tu cliente ya sirve para Minecraft {}.¦Seu cliente já serve para o Minecraft {}.¦Votre client convient déjà à Minecraft {}.¦Dein Client passt schon zu Minecraft {}.¦Ваш клиент уже подходит для Minecraft {}.¦你的客户端已适用于 Minecraft {}。¦今のままで Minecraft {} に使えます。
Found {} of {}, and {} had moved¦Encontrados {} de {}; {} se movieron¦Achados {} de {}; {} mudaram de lugar¦{} trouvés sur {}, dont {} déplacés¦{} von {} gefunden, {} verschoben¦Найдено {} из {}, сдвинулось: {}¦找到 {}/{}，其中 {} 个已移动¦{}/{} 個を発見、{} 個が移動
Switched off, because they weren't found:¦Desactivados por no encontrarse:¦Desligados por não serem achados:¦Désactivés, car introuvables :¦Ausgeschaltet, weil nicht gefunden:¦Выключены, так как не найдены:¦因未找到而关闭：¦見つからず無効にしたもの：
Nothing had to be switched off.¦No hizo falta desactivar nada.¦Nada precisou ser desligado.¦Rien n'a dû être désactivé.¦Nichts musste ausgeschaltet werden.¦Ничего не пришлось выключать.¦无需关闭任何功能。¦無効にしたものはありません。
Nobody has tried this build yet. If the game crashes, pick your old one again.¦Nadie ha probado esta versión. Si el juego se cierra, vuelve a la anterior.¦Ninguém testou esta versão. Se o jogo fechar, volte para a antiga.¦Personne n'a testé cette version. Si le jeu plante, reprenez l'ancienne.¦Diesen Build hat noch niemand getestet. Stürzt das Spiel ab, nimm wieder den alten.¦Эту сборку ещё никто не проверял. Если игра вылетает, верните старую.¦此版本尚未有人测试。如果游戏崩溃，请换回旧版本。¦まだ誰も試していません。落ちる場合は前のビルドに戻してください。
Couldn't update by itself¦No se pudo actualizar solo¦Não deu para atualizar sozinho¦Mise à jour automatique impossible¦Automatisch ging es nicht¦Не удалось обновить автоматически¦无法自动更新¦自動更新できませんでした
Too much changed in Minecraft {}. The client can't run without these:¦Minecraft {} cambió demasiado. Al cliente le falta esto:¦O Minecraft {} mudou demais. O cliente precisa disto:¦Minecraft {} a trop changé. Le client a besoin de :¦In Minecraft {} hat sich zu viel geändert. Das fehlt dem Client:¦Minecraft {} слишком изменился. Клиенту не хватает:¦Minecraft {} 改动过大。客户端缺少：¦Minecraft {} の変更が大きすぎます。足りないもの：
Use it¦Usarla¦Usar¦L'utiliser¦Benutzen¦Использовать¦使用¦使う
Back¦Volver¦Voltar¦Retour¦Zurück¦Назад¦返回¦戻る
Copy report¦Copiar informe¦Copiar relatório¦Copier le rapport¦Bericht kopieren¦Копировать отчёт¦复制报告¦レポートをコピー
Copied¦Copiado¦Copiado¦Copié¦Kopiert¦Скопировано¦已复制¦コピーしました
and {} more¦y {} más¦e mais {}¦et {} de plus¦und {} weitere¦и ещё {}¦以及另外 {} 项¦ほか{}件
{} chat commands¦{} comandos de chat¦{} comandos de chat¦{} commandes de chat¦{} Chatbefehle¦команд чата: {}¦{} 个聊天命令¦チャットコマンド{}個
Made by the updater for {}, not tested¦Hecho por el actualizador para {}, sin probar¦Feito pelo atualizador para {}, não testado¦Créé par la mise à jour pour {}, non testé¦Vom Updater für {} gebaut, ungetestet¦Создано обновлением для {}, не проверено¦由更新器为 {} 生成，未经测试¦更新機能が {} 用に作成、未確認
Could not find the Minecraft program¦No se encontró el programa de Minecraft¦O programa do Minecraft não foi achado¦Programme Minecraft introuvable¦Minecraft-Programm nicht gefunden¦Программа Minecraft не найдена¦找不到 Minecraft 程序¦Minecraft 本体が見つかりません
This build can't be updated. Use the one that came with the launcher.¦Esta versión no se puede actualizar. Usa la que vino con el launcher.¦Esta versão não pode ser atualizada. Use a que veio com o launcher.¦Cette version ne peut pas être mise à jour. Prenez celle fournie avec le lanceur.¦Dieser Build lässt sich nicht aktualisieren. Nimm den mitgelieferten.¦Эту сборку нельзя обновить. Возьмите ту, что шла с лаунчером.¦此版本无法更新，请使用启动器附带的版本。¦このビルドは更新できません。付属のものを使ってください。
Could not save the new client. Close Minecraft and try again.¦No se pudo guardar. Cierra Minecraft e inténtalo otra vez.¦Não deu para salvar. Feche o Minecraft e tente de novo.¦Enregistrement impossible. Fermez Minecraft et réessayez.¦Speichern ging nicht. Schließe Minecraft und versuche es erneut.¦Не удалось сохранить. Закройте Minecraft и повторите.¦无法保存。请关闭 Minecraft 后重试。¦保存できません。Minecraft を閉じてもう一度どうぞ。
The update stopped unexpectedly¦La actualización se detuvo¦A atualização parou¦La mise à jour s'est arrêtée¦Das Update wurde unerwartet beendet¦Обновление неожиданно прервалось¦更新意外中断¦更新が途中で止まりました
Get {}¦Obtener {}¦Baixar {}¦Obtenir {}¦{} holen¦Скачать {}¦获取 {}¦{} を入手
Updates¦Novedades¦Novidades¦Mises à jour¦Updates¦Обновления¦更新¦更新情報
WHAT'S NEW IN {}¦NOVEDADES DE LA {}¦NOVIDADES DA {}¦NOUVEAUTÉS DE LA {}¦NEU IN {}¦ЧТО НОВОГО В {}¦{} 版新内容¦{} の新機能
It replaces this launcher and your client, then restarts.¦Reemplaza este launcher y tu cliente, y se reinicia.¦Substitui este launcher e seu cliente, e reinicia.¦Il remplace ce lanceur et votre client, puis redémarre.¦Ersetzt diesen Launcher und deinen Client und startet neu.¦Заменит этот лаунчер и клиент и перезапустится.¦将替换此启动器和客户端，然后重启。¦このランチャーとクライアントを置き換えて再起動します。
Yorune {} is out!¦¡Ya salió Yorune {}!¦Saiu o Yorune {}!¦Yorune {} est sorti !¦Yorune {} ist da!¦Вышла Yorune {}!¦Yorune {} 已发布！¦Yorune {} が出ました！
Get it¦Obtener¦Baixar¦L'obtenir¦Holen¦Скачать¦获取¦入手
Later¦Luego¦Depois¦Plus tard¦Später¦Позже¦稍后¦あとで
Modules¦Módulos¦Módulos¦Modules¦Module¦Модули¦模块¦モジュール
Search modules...¦Buscar módulos...¦Buscar módulos...¦Chercher un module...¦Module suchen...¦Поиск модулей...¦搜索模块...¦モジュールを検索...
Live in your game¦En vivo en tu juego¦Ao vivo no seu jogo¦En direct dans le jeu¦Live im Spiel¦Сразу в игре¦游戏中即时生效¦ゲームにすぐ反映
Saved for your next game¦Guardado para la próxima¦Salvo para a próxima¦Gardé pour la prochaine partie¦Fürs nächste Spiel gespeichert¦Сохранено до запуска¦已保存，下次生效¦次回から反映
Applies when you close the game¦Se aplica al cerrar el juego¦Vale ao fechar o jogo¦Appliqué à la fermeture du jeu¦Gilt nach dem Schließen¦Применится после выхода¦关闭游戏后生效¦ゲーム終了後に反映
Couldn't save your settings¦No se pudieron guardar¦Não deu para salvar¦Enregistrement impossible¦Speichern fehlgeschlagen¦Не удалось сохранить¦无法保存设置¦保存できませんでした
Nothing called "{}"¦No hay nada llamado "{}"¦Nada chamado "{}"¦Rien ne s'appelle "{}"¦Nichts namens "{}"¦Нет ничего с именем "{}"¦没有名为“{}”的模块¦「{}」は見つかりません
Key¦Tecla¦Tecla¦Touche¦Taste¦Клавиша¦按键¦キー
Press a key...¦Pulsa una tecla...¦Aperte uma tecla...¦Appuyez...¦Taste drücken...¦Нажмите клавишу...¦请按键...¦キーを押す...
Esc cancels, Backspace clears¦Esc cancela, Retroceso borra¦Esc cancela, Backspace limpa¦Échap annule, Retour efface¦Esc bricht ab, Rücktaste löscht¦Esc отмена, Backspace сброс¦Esc 取消，退格清除¦Esc で中止、Backspace で消去
Reset settings¦Restablecer ajustes¦Redefinir ajustes¦Réinitialiser¦Zurücksetzen¦Сбросить настройки¦重置设置¦設定を元に戻す
MODULES THAT ARE ON¦MÓDULOS ACTIVOS¦MÓDULOS LIGADOS¦MODULES ACTIVÉS¦AKTIVE MODULE¦ВКЛЮЧЁННЫЕ МОДУЛИ¦已开启的模块¦オンのモジュール
New version¦Versión nueva¦Versão nova¦Nouvelle version¦Neue Version¦Новая версия¦新版本¦新しい版
Downloading¦Descargando¦Baixando¦Téléchargement¦Wird geladen¦Загрузка¦正在下载¦ダウンロード中
Tabs on the left¦Pestañas a la izquierda¦Abas à esquerda¦Onglets à gauche¦Reiter links¦Вкладки слева¦标签在左侧¦タブを左に
Tabs on top¦Pestañas arriba¦Abas em cima¦Onglets en haut¦Reiter oben¦Вкладки сверху¦标签在顶部¦タブを上に
Restarting...¦Reiniciando...¦Reiniciando...¦Redémarrage...¦Neustart...¦Перезапуск...¦正在重启...¦再起動中...
Look for new versions while the launcher is open¦Buscar versiones nuevas con el launcher abierto¦Procurar versões novas com o launcher aberto¦Chercher de nouvelles versions quand le lanceur est ouvert¦Bei offenem Launcher nach neuen Versionen suchen¦Искать новые версии, пока лаунчер открыт¦启动器打开时检查新版本¦ランチャーを開いている間、新しい版を探す
This is version {}¦Esta es la versión {}¦Esta é a versão {}¦Version actuelle : {}¦Das ist Version {}¦Это версия {}¦当前版本 {}¦現在のバージョン: {}
Check now¦Buscar ahora¦Procurar agora¦Vérifier maintenant¦Jetzt suchen¦Проверить сейчас¦立即检查¦今すぐ確認
Checking...¦Buscando...¦Procurando...¦Vérification...¦Suche...¦Проверяю...¦正在检查...¦確認中...
You have the newest version¦Tienes la versión más nueva¦Você tem a versão mais nova¦Vous avez la dernière version¦Du hast die neueste Version¦У вас самая новая версия¦已是最新版本¦最新版です
Version {} is ready¦La versión {} está lista¦A versão {} está pronta¦La version {} est prête¦Version {} ist da¦Доступна версия {}¦{} 版已可用¦バージョン {} があります
Couldn't reach GitHub¦No se pudo conectar con GitHub¦Não deu para conectar ao GitHub¦GitHub est injoignable¦GitHub ist nicht erreichbar¦GitHub недоступен¦无法连接 GitHub¦GitHub に接続できません
The download failed. Check your internet and try again.¦Falló la descarga. Revisa tu conexión e inténtalo otra vez.¦O download falhou. Veja sua internet e tente de novo.¦Échec du téléchargement. Vérifiez votre connexion et réessayez.¦Download fehlgeschlagen. Prüfe dein Internet und versuche es erneut.¦Не удалось скачать. Проверьте интернет и повторите.¦下载失败。请检查网络后重试。¦ダウンロードに失敗しました。通信を確認してもう一度どうぞ。
The download was damaged. Try again.¦La descarga llegó dañada. Inténtalo otra vez.¦O download veio danificado. Tente de novo.¦Le téléchargement est endommagé. Réessayez.¦Der Download war beschädigt. Versuche es erneut.¦Файл повреждён при загрузке. Повторите.¦下载的文件已损坏。请重试。¦ファイルが壊れていました。もう一度どうぞ。
Couldn't replace the old files. Move the launcher to a normal folder, such as Documents.¦No se pudieron cambiar los archivos. Mueve el launcher a una carpeta normal, como Documentos.¦Não deu para trocar os arquivos. Mova o launcher para uma pasta comum, como Documentos.¦Impossible de remplacer les fichiers. Déplacez le lanceur dans un dossier normal, comme Documents.¦Die alten Dateien ließen sich nicht ersetzen. Verschiebe den Launcher in einen normalen Ordner, etwa Dokumente.¦Не удалось заменить файлы. Переместите лаунчер в обычную папку, например «Документы».¦无法替换旧文件。请把启动器移到普通文件夹，例如“文档”。¦古いファイルを置き換えられません。ドキュメントなど普通のフォルダーに移してください。
Minecraft news¦Noticias de Minecraft¦Notícias do Minecraft¦Actus Minecraft¦Minecraft-News¦Новости Minecraft¦Minecraft 新闻¦Minecraft ニュース
NEWS¦NOTICIAS¦NOTÍCIAS¦ACTUALITÉS¦NEWS¦НОВОСТИ¦新闻¦ニュース
Headlines at the top right, from Mojang's own launcher¦Titulares arriba a la derecha, del launcher de Mojang¦Manchetes no canto superior direito, do launcher da Mojang¦Titres en haut à droite, depuis le lanceur de Mojang¦Schlagzeilen oben rechts, aus Mojangs eigenem Launcher¦Заголовки справа вверху из лаунчера Mojang¦右上角的头条，来自 Mojang 启动器¦右上の見出し、Mojang のランチャーから
All¦Todo¦Tudo¦Tout¦Alles¦Все¦全部¦すべて
Game updates¦Actualizaciones¦Atualizações¦Mises à jour¦Spiel-Updates¦Обновления игры¦游戏更新¦アップデート
News¦Noticias¦Notícias¦Actus¦News¦Новости¦新闻¦ニュース
Update {}¦Versión {}¦Versão {}¦Version {}¦Update {}¦Обновление {}¦更新 {}¦更新 {}
Today¦Hoy¦Hoje¦Aujourd'hui¦Heute¦Сегодня¦今天¦今日
Loading...¦Cargando...¦Carregando...¦Chargement...¦Lädt...¦Загрузка...¦加载中...¦読み込み中...
Nothing here yet¦Aún no hay nada¦Nada aqui ainda¦Rien pour l'instant¦Noch nichts da¦Пока пусто¦暂无内容¦まだ何もありません
Couldn't load the news. Check your internet.¦No se pudieron cargar las noticias. Revisa tu conexión.¦Não deu para carregar as notícias. Veja sua internet.¦Impossible de charger les actus. Vérifiez votre connexion.¦News konnten nicht geladen werden. Prüfe dein Internet.¦Не удалось загрузить новости. Проверьте интернет.¦无法加载新闻，请检查网络。¦ニュースを読み込めません。接続を確認してください。
Read on minecraft.net¦Leer en minecraft.net¦Ler no minecraft.net¦Lire sur minecraft.net¦Auf minecraft.net lesen¦Читать на minecraft.net¦在 minecraft.net 阅读¦minecraft.net で読む
Get started¦Empezar¦Começar¦Commencer¦Los geht's¦Начать¦开始使用¦はじめる
"""


def rows(text):
    out = []
    for line in text.strip().split("\n"):
        fields = line.split("¦")
        assert len(fields) == 8, f"{len(fields)} languages in: {line[:60]}"
        assert all(fields), f"empty translation in: {line[:60]}"
        assert len({f.count('{}') for f in fields}) == 1, f"different number of {{}} in: {line[:60]}"
        out.append(fields)
    keys = [r[0] for r in out]
    assert len(keys) == len(set(keys)), f"listed twice: {[k for k in set(keys) if keys.count(k) > 1]}"
    return out


def quoted(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    menu, launcher = rows(MENU), rows(LAUNCHER)
    # a flat blob cannot hold pointer tables, so the menu's table is one run of zero-ended strings
    lines = ["/* Made by lang_26_71.py - edit that, not this. Each phrase: the eight languages, zero-ended. */",
             "static const char g_tr_blob[] ="]
    lines += ["    " + " ".join(f'{quoted(f)} "\\0"' for f in row) for row in menu]
    lines += ["    ;", ""]
    (ROOT / "yorune_lang_26_71.h").write_text("\n".join(lines), encoding="utf-8")

    have = {r[0] for r in launcher}
    launcher += [r for r in menu if r[0] not in have]
    lines = ["// Made by lang_26_71.py - edit that, not this.", "pub const TABLE: &[[&str; 8]] = &["]
    lines += ["    [" + ", ".join(quoted(f) for f in row) + "]," for row in launcher]
    lines += ["];", ""]
    (ROOT.parent / "launcher" / "src" / "lang_table.rs").write_text("\n".join(lines), encoding="utf-8")
    print(f"menu phrases: {len(menu)}, launcher phrases: {len(launcher)}, 8 languages each")


if __name__ == "__main__":
    main()
