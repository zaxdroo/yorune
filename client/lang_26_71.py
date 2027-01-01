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
On¦Encendido¦Ligado¦Activé¦An¦Вкл¦开启¦オン
On/off¦Activar¦Ligar¦Activer¦An/Aus¦Вкл/выкл¦开关¦オン/オフ
Hold¦Mantén¦Segure¦Maintenir¦Halten¦Держать¦长按¦長押し
Choose¦Elegir¦Escolher¦Choisir¦Wählen¦Выбор¦选择¦選ぶ
Open¦Abrir¦Abrir¦Ouvrir¦Öffnen¦Открыть¦打开¦開く
Close¦Cerrar¦Fechar¦Fermer¦Schließen¦Закрыть¦关闭¦閉じる
Change¦Cambiar¦Trocar¦Changer¦Ändern¦Сменить¦更换¦変更
Done¦Listo¦Pronto¦Terminé¦Fertig¦Готово¦完成¦完了
Settings¦Ajustes¦Ajustes¦Réglages¦Optionen¦Настройки¦设置¦設定
Seed¦Semilla¦Semente¦Graine¦Seed¦Сид¦种子¦シード
Overworld¦Superficie¦Superfície¦Surface¦Oberwelt¦Верхний мир¦主世界¦地上
Nether¦Nether¦Nether¦Nether¦Nether¦Незер¦下界¦ネザー
End¦End¦End¦End¦Ende¦Энд¦末地¦エンド
Village¦Aldea¦Vila¦Village¦Dorf¦Деревня¦村庄¦村
Pillager Outpost¦Puesto saqueador¦Posto saqueador¦Avant-poste¦Plünderer-Außenposten¦Аванпост¦掠夺者前哨站¦略奪隊の前哨基地
Desert Pyramid¦Pirámide del desierto¦Pirâmide do deserto¦Pyramide du désert¦Wüstenpyramide¦Пирамида¦沙漠神殿¦砂漠のピラミッド
Jungle Temple¦Templo de la jungla¦Templo da selva¦Temple de la jungle¦Dschungeltempel¦Храм в джунглях¦丛林神庙¦ジャングルの寺院
Witch Hut¦Cabaña de bruja¦Cabana de bruxa¦Cabane de sorcière¦Hexenhütte¦Хижина ведьмы¦女巫小屋¦ウィッチの小屋
Igloo¦Iglú¦Iglu¦Igloo¦Iglu¦Иглу¦雪屋¦イグルー
Ocean Monument¦Monumento oceánico¦Monumento oceânico¦Monument océanique¦Ozeanmonument¦Подводная крепость¦海底神殿¦海底神殿
Woodland Mansion¦Mansión del bosque¦Mansão da floresta¦Manoir¦Waldanwesen¦Лесной особняк¦林地府邸¦森の洋館
Shipwreck¦Naufragio¦Naufrágio¦Épave¦Schiffswrack¦Затонувший корабль¦沉船¦難破船
Ocean Ruins¦Ruinas oceánicas¦Ruínas oceânicas¦Ruines océaniques¦Ozeanruinen¦Подводные руины¦海底废墟¦海底遺跡
Buried Treasure¦Tesoro enterrado¦Tesouro enterrado¦Trésor enfoui¦Vergrabener Schatz¦Клад¦埋藏的宝藏¦埋もれた宝
Ruined Portal¦Portal en ruinas¦Portal em ruínas¦Portail en ruine¦Portalruine¦Разрушенный портал¦废弃传送门¦荒廃したポータル
Mineshaft¦Mina abandonada¦Mina abandonada¦Mine abandonnée¦Mine¦Шахта¦废弃矿井¦廃坑
Stronghold¦Fortaleza¦Fortaleza¦Fort¦Festung¦Крепость¦要塞¦要塞
Ancient City¦Ciudad antigua¦Cidade ancestral¦Cité antique¦Antike Stadt¦Древний город¦远古城市¦古代都市
Trial Chambers¦Cámaras de desafío¦Câmaras de desafio¦Chambres des épreuves¦Prüfungskammern¦Залы испытаний¦试炼密室¦トライアルチャンバー
Trail Ruins¦Ruinas del sendero¦Ruínas da trilha¦Ruines de sentier¦Pfadruinen¦Руины тропы¦古迹废墟¦旅路の遺跡
Abandoned Camp¦Campamento abandonado¦Acampamento abandonado¦Camp abandonné¦Verlassenes Lager¦Покинутый лагерь¦废弃营地¦放棄されたキャンプ
Nether Fortress¦Fortaleza del Nether¦Fortaleza do Nether¦Forteresse du Nether¦Netherfestung¦Крепость Незера¦下界要塞¦ネザー要塞
Bastion Remnant¦Bastión en ruinas¦Bastião em ruínas¦Vestiges de bastion¦Bastionsruine¦Руины бастиона¦堡垒遗迹¦砦の遺跡
End City¦Ciudad del End¦Cidade do End¦Cité de l'End¦Endsiedlung¦Город Края¦末地城¦エンドシティ
Pick a structure on the left¦Elige una estructura a la izquierda¦Escolha uma estrutura à esquerda¦Choisis une structure à gauche¦Wähle links ein Bauwerk¦Выберите строение слева¦在左侧选择结构¦左で建造物を選択
Looking...¦Buscando...¦Procurando...¦Recherche...¦Suche läuft...¦Поиск...¦正在寻找...¦探しています...
Nothing near you¦Nada cerca de ti¦Nada perto de você¦Rien près de toi¦Nichts in der Nähe¦Рядом ничего нет¦附近没有¦近くにありません
Join a world first¦Entra primero en un mundo¦Entre antes em um mundo¦Rejoins d'abord un monde¦Betritt zuerst eine Welt¦Сначала зайдите в мир¦请先进入世界¦先にワールドに入ってください
This server keeps its seed secret¦Este servidor oculta su semilla¦Este servidor esconde a semente¦Ce serveur cache sa graine¦Dieser Server verrät den Seed nicht¦Сервер скрывает сид¦此服务器隐藏了种子¦このサーバーはシードを隠しています
The bot is on its way¦El bot está en camino¦O bot está a caminho¦Le bot est en route¦Der Bot ist unterwegs¦Бот уже в пути¦机器人正在前往¦ボットが移動中です
Stop¦Parar¦Parar¦Arrêter¦Stopp¦Стоп¦停止¦停止
Click a place to go there¦Pulsa un lugar para ir allí¦Clique em um lugar para ir até lá¦Clique sur un lieu pour y aller¦Klicke einen Ort an, um hinzugehen¦Нажмите на место, чтобы пойти туда¦点击地点即可前往¦場所をクリックして移動
Take me there¦Llévame allí¦Leve-me até lá¦Emmène-moi¦Bring mich hin¦Отведи меня¦带我去¦連れて行って
Take loot¦Botín¦Pegar loot¦Butin¦Beute¦Лут¦拿战利品¦戦利品
Wall in¦Encerrarse¦Cercar-se¦S'emmurer¦Einmauern¦Стены¦围起来¦囲う
When it is there it walls itself in, so nothing can kill you while you are away¦Al llegar se encierra entre bloques, para que nada te mate mientras no estás¦Ao chegar ele se cerca de blocos, para nada matar você enquanto está fora¦Arrivé, il s'emmure : rien ne peut te tuer pendant ton absence¦Am Ziel mauert er sich ein, damit dich nichts tötet, während du weg bist¦На месте он строит стены вокруг себя, чтобы вас никто не убил, пока вас нет¦到达后会用方块把自己围起来，你离开时不会被杀¦着いたら自分をブロックで囲うので、離れていても倒されません
Go anyway¦Ir igual¦Ir mesmo assim¦Y aller quand même¦Trotzdem los¦Всё равно идти¦仍然前往¦それでも行く
Needs a pickaxe¦Hace falta un pico¦Falta uma picareta¦Il faut une pioche¦Braucht eine Spitzhacke¦Нужна кирка¦需要一把镐¦ツルハシが必要
blocks to dig¦bloques que picar¦blocos para cavar¦blocs à creuser¦Blöcke zu graben¦блоков копать¦个方块要挖¦ブロック掘る
Put your pickaxe on the hotbar¦Pon tu pico en la barra rápida¦Coloque sua picareta na barra rápida¦Mets ta pioche dans la barre d'accès rapide¦Leg deine Spitzhacke in die Schnellleiste¦Положите кирку на панель быстрого доступа¦把镐放到快捷栏¦ツルハシをホットバーに入れてください
Pickaxe breaks on the way¦El pico se romperá en el camino¦A picareta vai quebrar no caminho¦La pioche cassera en route¦Spitzhacke bricht unterwegs¦Кирка сломается в пути¦镐会在途中损坏¦途中でツルハシが壊れます
Take food along: too hungry for that way¦Lleva comida: demasiada hambre para ese camino¦Leve comida: fome demais para esse caminho¦Prends à manger : trop faim pour ce trajet¦Nimm Essen mit: zu hungrig für den Weg¦Возьмите еду: для такого пути слишком голодно¦带上食物：太饿走不了这么远¦食べ物を持って行ってください。空腹すぎます
You have what it takes¦Tienes lo necesario¦Você tem o necessário¦Tu as ce qu'il faut¦Du hast alles Nötige¦У вас есть всё нужное¦你已准备充分¦準備はできています
Counted in the blocks on the way there¦Contado en los bloques del camino¦Contado nos blocos do caminho¦Compté dans les blocs sur le trajet¦Gezählt an den Blöcken auf dem Weg¦Посчитано по блокам на пути¦根据路上的方块计算¦途中のブロックを数えた結果です
Part of the way is not loaded yet: that part is estimated from the rest¦Parte del camino aún no está cargada: se estima por el resto¦Parte do caminho ainda não carregou: é estimada pelo resto¦Une partie du trajet n'est pas encore chargée : elle est estimée d'après le reste¦Ein Teil des Weges ist noch nicht geladen: Der ist aus dem Rest geschätzt¦Часть пути ещё не загружена: она оценена по остальной¦部分路程尚未加载，按其余部分估算¦道の一部は未読み込みのため、残りから推定しています
How to add your own builds¦Cómo añadir tus construcciones¦Como adicionar suas construções¦Comment ajouter tes constructions¦So fügst du eigene Bauten hinzu¦Как добавить свои постройки¦如何添加自己的建筑¦自分の建築を追加する方法
Your own builds¦Tus propias construcciones¦Suas próprias construções¦Tes propres constructions¦Deine eigenen Bauten¦Ваши постройки¦你自己的建筑¦自分の建築
1. Open folder: your build files go in there¦1. Abrir carpeta: ahí van tus archivos¦1. Abrir pasta: seus arquivos vão lá¦1. Ouvrir le dossier : tes fichiers vont là¦1. Ordner öffnen: Da kommen deine Dateien rein¦1. Открыть папку: туда кладут файлы¦1. 打开文件夹：建筑文件放在里面¦1. フォルダーを開く：ファイルはここに入れます
2. Put a file in: .litematic, .schem, .nbt or .mcstructure¦2. Mete un archivo: .litematic, .schem, .nbt o .mcstructure¦2. Coloque um arquivo: .litematic, .schem, .nbt ou .mcstructure¦2. Mets-y un fichier : .litematic, .schem, .nbt ou .mcstructure¦2. Leg eine Datei rein: .litematic, .schem, .nbt oder .mcstructure¦2. Положите файл: .litematic, .schem, .nbt или .mcstructure¦2. 放入文件：.litematic、.schem、.nbt 或 .mcstructure¦2. ファイルを入れる：.litematic、.schem、.nbt、.mcstructure
3. Press Refresh: it shows up on the left¦3. Pulsa Actualizar: aparece a la izquierda¦3. Aperte Atualizar: aparece à esquerda¦3. Appuie sur Actualiser : il apparaît à gauche¦3. Aktualisieren drücken: Links steht er dann¦3. Нажмите «Обновить»: появится слева¦3. 按刷新：它会出现在左边¦3. 更新を押すと左に出ます
Where from? Search the web for: iron farm litematic, house schem ...¦¿De dónde? Busca en la web: iron farm litematic, house schem ...¦De onde? Procure na web: iron farm litematic, house schem ...¦D'où ? Cherche sur le web : iron farm litematic, house schem ...¦Woher? Such im Netz nach: iron farm litematic, house schem ...¦Откуда? Ищите в сети: iron farm litematic, house schem ...¦从哪里找？在网上搜索：iron farm litematic、house schem ...¦どこで？ウェブで検索：iron farm litematic、house schem ...
Or your own: structure block, Save, then Export¦O la tuya: bloque de estructura, Guardar, luego Exportar¦Ou a sua: bloco de estrutura, Salvar, depois Exportar¦Ou la tienne : bloc de structure, Sauvegarder, puis Exporter¦Oder dein eigener: Konstruktionsblock, Speichern, dann Exportieren¦Или свою: структурный блок, «Сохранить», потом «Экспорт»¦或你自己的：结构方块，保存，然后导出¦または自作：ストラクチャーブロックで保存、次にエクスポート
.schematic, .zip and whole worlds do not work¦.schematic, .zip y mundos enteros no sirven¦.schematic, .zip e mundos inteiros não funcionam¦.schematic, .zip et mondes entiers ne marchent pas¦.schematic, .zip und ganze Welten gehen nicht¦.schematic, .zip и целые миры не подходят¦.schematic、.zip 和整个世界不行¦.schematic、.zip、ワールド全体は使えません
More in the READ ME in that folder¦Más en el READ ME de esa carpeta¦Mais no READ ME dessa pasta¦Plus dans le READ ME de ce dossier¦Mehr im READ ME in dem Ordner¦Подробнее в READ ME в этой папке¦更多内容见该文件夹里的 READ ME¦詳しくはフォルダー内の READ ME
packed: unpack it first¦comprimido: descomprímelo antes¦compactado: descompacte antes¦compressé : décompresse-le d'abord¦gepackt: erst entpacken¦архив: сначала распакуйте¦压缩包：请先解压¦圧縮ファイル：先に展開してください
an old format: save it as .schem¦formato antiguo: guárdalo como .schem¦formato antigo: salve como .schem¦ancien format : enregistre-le en .schem¦altes Format: als .schem speichern¦старый формат: сохраните как .schem¦旧格式：请另存为 .schem¦古い形式：.schem で保存し直してください
a whole world, not a build¦un mundo entero, no una construcción¦um mundo inteiro, não uma construção¦un monde entier, pas une construction¦eine ganze Welt, kein Bau¦целый мир, а не постройка¦整个世界，不是建筑¦建築ではなくワールド全体です
not a build file¦no es un archivo de construcción¦não é um arquivo de construção¦pas un fichier de construction¦keine Bau-Datei¦не файл постройки¦不是建筑文件¦建築ファイルではありません
Press ? again for the block list¦Pulsa ? otra vez para la lista de bloques¦Aperte ? de novo para a lista de blocos¦Rappuie sur ? pour la liste des blocs¦Nochmal ? drücken für die Blockliste¦Нажмите ? ещё раз для списка блоков¦再按一次 ? 查看方块清单¦もう一度 ? を押すとブロック一覧
Safe: walled in¦A salvo: encerrado¦Seguro: cercado¦En sécurité : emmuré¦Sicher: eingemauert¦Безопасно: за стенами¦安全：已围起来¦安全：囲い済み
Walling itself in¦Encerrándose¦Cercando-se¦S'emmure¦Mauert sich ein¦Строит стены вокруг себя¦正在围起来¦囲っています
Finding out what is missing¦Averiguando qué falta¦Descobrindo o que falta¦Cherche ce qui manque¦Findet heraus, was fehlt¦Выясняет, чего не хватает¦正在查明缺少什么¦足りないものを確認中
Build¦Construir¦Construir¦Construire¦Bauen¦Стройка¦建造¦建築
Pick a build, place it, then build it¦Elige, colócala y constrúyela¦Escolha, posicione e construa¦Choisis, place, puis construis¦Bauwerk wählen, hinstellen, bauen¦Выбери, поставь и строй¦选择建筑，放置，然后建造¦選んで、置いて、建てる
File¦Archivo¦Arquivo¦Fichier¦Datei¦Файл¦文件¦ファイル
Open folder¦Abrir carpeta¦Abrir pasta¦Ouvrir le dossier¦Ordner öffnen¦Открыть папку¦打开文件夹¦フォルダーを開く
Refresh¦Actualizar¦Atualizar¦Actualiser¦Neu laden¦Обновить¦刷新¦更新
Looked again¦Actualizado¦Atualizado¦Actualisé¦Neu geladen¦Обновлено¦已刷新¦更新しました
Put .mcstructure, .schem, .litematic or .nbt files in there¦Pon ahí archivos .mcstructure, .schem, .litematic o .nbt¦Coloque lá arquivos .mcstructure, .schem, .litematic ou .nbt¦Mets-y des fichiers .mcstructure, .schem, .litematic ou .nbt¦Dort .mcstructure-, .schem-, .litematic- oder .nbt-Dateien ablegen¦Положи туда файлы .mcstructure, .schem, .litematic или .nbt¦把 .mcstructure、.schem、.litematic 或 .nbt 文件放进去¦.mcstructure / .schem / .litematic / .nbt を入れる
Put build files in this folder, then press Refresh¦Pon los archivos en esta carpeta y pulsa Actualizar¦Coloque os arquivos nesta pasta e clique em Atualizar¦Mets les fichiers dans ce dossier, puis Actualiser¦Dateien in diesen Ordner legen, dann Neu laden¦Положи файлы в эту папку и нажми Обновить¦把文件放进这个文件夹，然后点刷新¦このフォルダに入れて「更新」を押す
Pick a build on the left¦Elige una construcción¦Escolha uma construção¦Choisis une construction¦Links ein Bauwerk wählen¦Выбери постройку слева¦在左边选择建筑¦左から建築を選ぶ
blocks¦bloques¦blocos¦blocs¦Blöcke¦блоков¦个方块¦ブロック
Get them¦Obtener¦Obter¦Obtenir¦Holen¦Взять¦获取¦入手
Red is still missing¦Lo rojo aún falta¦O vermelho ainda falta¦Le rouge manque encore¦Rot fehlt noch¦Красного ещё не хватает¦红色的还缺少¦赤は足りないもの
You have all of it¦Lo tienes todo¦Você tem tudo¦Vous avez tout¦Du hast alles¦У вас есть всё¦材料齐全¦すべてそろっています
In your own worlds: puts what is missing in your bag¦En tus mundos: te da lo que falta¦Nos seus mundos: dá o que falta¦Dans tes mondes : donne ce qui manque¦In eigenen Welten: gibt dir, was fehlt¦В своих мирах: даёт недостающее¦在自己的世界里：补齐缺少的方块¦自分のワールドで足りない物を入れる
The bot is building¦El bot está construyendo¦O bot está construindo¦Le bot construit¦Der Bot baut¦Бот строит¦机器人正在建造¦ボットが建築中
Close the menu, then right-click where it goes¦Cierra el menú y haz clic derecho donde va¦Feche o menu e clique com o direito no lugar¦Ferme le menu, puis clic droit à l'endroit voulu¦Menü schließen, dann Rechtsklick auf die Stelle¦Закрой меню и нажми ПКМ на место¦关闭菜单，然后右键点击位置¦メニューを閉じて、置く場所を右クリック
Place it¦Colocar¦Posicionar¦Placer¦Hinstellen¦Поставить¦放置¦置く
Move it¦Mover¦Mover¦Déplacer¦Versetzen¦Переставить¦移动¦移動
Shows it in the world: green, or red where blocks are missing¦Se ve en el mundo: verde, o rojo si faltan bloques¦Aparece no mundo: verde, ou vermelho se faltam blocos¦Visible dans le monde : vert, ou rouge s'il manque des blocs¦Zeigt es in der Welt: grün, rot wo Blöcke fehlen¦Видно в мире: зелёный, красный — блоков не хватает¦在世界中显示：绿色，缺方块处为红色¦ワールドに表示：緑、足りない所は赤
Turn¦Girar¦Girar¦Tourner¦Drehen¦Повернуть¦旋转¦回す
Remove¦Quitar¦Remover¦Retirer¦Entfernen¦Убрать¦移除¦消す
Build it¦Construir¦Construir¦Construire¦Bauen¦Построить¦开始建造¦建てる
The bot walks there and builds it with what you carry and what lies in your chests¦El bot va y lo construye con lo que llevas y lo que hay en tus cofres¦O bot vai e constrói com o que você leva e o que há nos baús¦Le bot y va et construit avec ce que tu portes et ce qu'il y a dans tes coffres¦Der Bot geht hin und baut mit dem, was du trägst und was in deinen Truhen liegt¦Бот придёт и построит из того, что у вас с собой и в сундуках¦机器人会走过去，用你携带的和箱子里的材料建造¦持ち物とチェストの中身を使ってボットが建てる
Creative: blocks come by themselves¦Creativo: los bloques llegan solos¦Criativo: os blocos vêm sozinhos¦Créatif : les blocs viennent seuls¦Kreativ: Blöcke kommen von selbst¦Творческий: блоки берутся сами¦创造模式：方块自动出现¦クリエイティブ：ブロックは自動
Get it all¦Traer todo¦Pegar tudo¦Tout prendre¦Alles holen¦Взять всё¦全部拿来¦全部用意
Puts everything for this build in your bag. What does not fit goes into chests the bot puts beside the build¦Pone todo lo necesario en tu bolsa. Lo que no cabe va a cofres que el bot coloca junto a la construcción¦Põe tudo desta construção na sua bolsa. O que não couber vai para baús que o bot coloca ao lado¦Met tout ce qu'il faut dans ton sac. Ce qui n'y tient pas va dans des coffres que le bot pose à côté¦Legt alles für dieses Bauwerk in deine Tasche. Was nicht passt, kommt in Truhen, die der Bot daneben stellt¦Кладёт всё для постройки в сумку. Что не влезет, бот сложит в сундуки рядом¦把建造所需的一切放进背包。放不下的会装进机器人在旁边放置的箱子¦この建築に要る物を全部持ち物へ。入らない分はボットが横に置くチェストへ
Place the build first¦Coloca primero la construcción¦Posicione a construção primeiro¦Place d'abord la construction¦Stell das Bauwerk zuerst hin¦Сначала поставьте постройку¦请先放置建筑¦先に建築を置いてください
The bot is getting everything¦El bot está trayendo todo¦O bot está pegando tudo¦Le bot prend tout¦Der Bot holt alles¦Бот собирает всё¦机器人正在拿取一切¦ボットが全部用意中
Getting everything¦Trayendo todo¦Pegando tudo¦Prend tout¦Holt alles¦Собирает всё¦正在拿取一切¦全部用意している
Putting a chest down¦Colocando un cofre¦Colocando um baú¦Pose un coffre¦Stellt eine Truhe hin¦Ставит сундук¦放置箱子¦チェストを置いている
Putting things into the chest¦Guardando en el cofre¦Guardando no baú¦Range dans le coffre¦Legt Sachen in die Truhe¦Складывает в сундук¦放入箱子¦チェストに入れている
chest¦cofre¦baú¦coffre¦Truhe¦сундук¦个箱子¦個のチェスト
chests¦cofres¦baús¦coffres¦Truhen¦сундуков¦个箱子¦個のチェスト
Materials in chests?¦¿Materiales en cofres?¦Materiais em baús?¦Matériaux dans des coffres ?¦Material in Truhen?¦Материалы в сундуках?¦材料在箱子里？¦材料はチェストの中？
Use chests¦Usar cofres¦Usar baús¦Coffres¦Truhen nutzen¦Сундуки¦使用箱子¦チェスト使用
Forget¦Olvidar¦Esquecer¦Oublier¦Löschen¦Забыть¦忘记¦忘れる
Close the menu, then open each chest once¦Cierra el menú y abre cada cofre una vez¦Feche o menu e abra cada baú uma vez¦Ferme le menu, puis ouvre chaque coffre une fois¦Menü schließen, dann jede Truhe einmal öffnen¦Закройте меню и откройте каждый сундук один раз¦关闭菜单，然后把每个箱子打开一次¦メニューを閉じて、各チェストを一度開ける
Open the chests your materials lie in, one after the other. The bot counts them and takes what it needs¦Abre uno tras otro los cofres con tus materiales. El bot los cuenta y toma lo que necesita¦Abra um por um os baús com seus materiais. O bot conta e pega o que precisa¦Ouvre un à un les coffres de tes matériaux. Le bot compte et prend ce qu'il lui faut¦Öffne nacheinander die Truhen mit deinem Material. Der Bot zählt es und nimmt, was er braucht¦Откройте по очереди сундуки с материалами. Бот сосчитает и возьмёт нужное¦依次打开放材料的箱子。机器人会清点并取走所需¦材料の入ったチェストを順に開ける。ボットが数えて必要な分を取る
of them in your chests¦de ellos en tus cofres¦deles nos seus baús¦d'entre eux dans tes coffres¦davon in deinen Truhen¦из них в сундуках¦在你的箱子里¦個はチェストの中
Close the menu to watch¦Cierra el menú para verlo¦Feche o menu para ver¦Ferme le menu pour regarder¦Menü schließen zum Zusehen¦Закрой меню и смотри¦关闭菜单观看¦メニューを閉じて見る
Up¦Arr.¦Cima¦Haut¦Hoch¦Вверх¦上¦上
Down¦Abj.¦Baixo¦Bas¦Runter¦Вниз¦下¦下
N¦N¦N¦N¦N¦С¦北¦北
S¦S¦S¦S¦S¦Ю¦南¦南
W¦O¦O¦O¦W¦З¦西¦西
E¦E¦L¦E¦O¦В¦东¦東
Layer¦Capa¦Camada¦Couche¦Schicht¦Слой¦分层¦層
Dig¦Cavar¦Cavar¦Creuser¦Graben¦Копать¦挖掘¦掘る
Shows only the lowest layer that is not finished: for building by hand¦Solo la capa más baja sin terminar: para construir a mano¦Só a camada mais baixa inacabada: para construir à mão¦Seulement la couche la plus basse non finie : pour construire à la main¦Nur die unterste unfertige Schicht: zum Bauen von Hand¦Только нижний незаконченный слой: чтобы строить самому¦只显示最低的未完成层：方便手动建造¦未完成の一番下の層だけ表示：手で建てる時に
On: digs away the ground where the build has air¦Activo: cava donde la construcción tiene aire¦Ativo: cava onde a construção tem ar¦Actif : creuse là où la construction a de l'air¦An: gräbt Erde weg, wo das Bauwerk Luft hat¦Вкл: убирает землю там, где в постройке воздух¦开启：挖掉建筑空处的泥土¦オン：空間になる所の地面を掘る
Wheat Farm¦Granja de trigo¦Fazenda de trigo¦Ferme de blé¦Weizenfarm¦Пшеничная ферма¦小麦农场¦小麦畑
Sugar Cane Farm¦Granja de caña¦Fazenda de cana¦Ferme de canne¦Zuckerrohrfarm¦Ферма тростника¦甘蔗农场¦サトウキビ農場
Stone Generator¦Generador de piedra¦Gerador de pedra¦Générateur de pierre¦Steingenerator¦Генератор камня¦刷石机¦丸石製造機
Starter House¦Casa inicial¦Casa inicial¦Première maison¦Starthaus¦Первый дом¦新手小屋¦はじめの家
Nether Portal¦Portal del Nether¦Portal do Nether¦Portail du Nether¦Netherportal¦Портал в Незер¦下界传送门¦ネザーポータル
Enchanting Room¦Sala de encantar¦Sala de encantar¦Salle d'enchantement¦Zauberzimmer¦Комната чар¦附魔室¦エンチャント部屋
Animal Pen¦Corral¦Cercado¦Enclos¦Tiergehege¦Загон¦动物围栏¦動物の囲い
Building¦Construyendo¦Construindo¦Construit¦Baut¦Строит¦建造中¦建築中
Making room¦Haciendo sitio¦Abrindo espaço¦Fait de la place¦Macht Platz¦Расчищает¦清理空间¦場所を空けている
Checking¦Comprobando¦Verificando¦Vérifie¦Prüft¦Проверяет¦检查中¦確認中
Waiting¦Esperando¦Esperando¦Attend¦Wartet¦Ждёт¦等待中¦待機中
Needs more blocks¦Faltan bloques¦Faltam blocos¦Il manque des blocs¦Braucht mehr Blöcke¦Нужны блоки¦需要更多方块¦ブロックが足りない
Cleaning up¦Limpiando¦Limpando¦Nettoie¦Räumt auf¦Убирает за собой¦收尾清理¦片付け中
Building a support¦Haciendo un apoyo¦Fazendo um apoio¦Fait un support¦Baut eine Stütze¦Ставит опору¦搭建支撑¦足場を作っている
Taking blocks out of the bag¦Sacando bloques¦Pegando blocos¦Prend des blocs¦Holt Blöcke aus der Tasche¦Достаёт блоки¦从背包取方块¦持ち物から取り出し中
Looking at the plan¦Mirando el plano¦Vendo o plano¦Regarde le plan¦Sieht sich den Plan an¦Смотрит план¦查看图纸¦設計図を確認中
Somebody stands there¦Hay alguien ahí¦Há alguém ali¦Quelqu'un est là¦Da steht jemand¦Там кто-то стоит¦有人站在那里¦誰かが立っている
This file is damaged¦Archivo dañado¦Arquivo danificado¦Fichier abîmé¦Die Datei ist beschädigt¦Файл повреждён¦文件已损坏¦ファイルが壊れている
This file has no blocks¦El archivo no tiene bloques¦O arquivo não tem blocos¦Ce fichier n'a pas de blocs¦Die Datei hat keine Blöcke¦В файле нет блоков¦文件里没有方块¦ブロックがない
That build is too big¦Demasiado grande¦Grande demais¦Trop grand¦Zu groß¦Слишком большая¦建筑太大¦大きすぎる
Your bag is full: build a part, then get the rest¦Bolsa llena: construye una parte y pide el resto¦Bolsa cheia: construa uma parte e pegue o resto¦Sac plein : construis une partie, puis prends le reste¦Tasche voll: erst einen Teil bauen, dann den Rest holen¦Сумка полна: построй часть, потом возьми остальное¦背包已满：先建一部分，再拿剩下的¦持ち物が一杯：少し建ててから残りを
Empties the chests there into your bag¦Vacía los cofres en tu inventario¦Esvazia os baús no seu inventário¦Vide les coffres dans ton inventaire¦Leert die Truhen dort in dein Inventar¦Забирает всё из сундуков в инвентарь¦把那里的箱子搬进物品栏¦チェストの中身を持ち物に入れる
In the Overworld¦En la superficie¦Na superfície¦À la surface¦In der Oberwelt¦В верхнем мире¦在主世界¦地上にあります
In the Nether¦En el Nether¦No Nether¦Dans le Nether¦Im Nether¦В Незере¦在下界¦ネザーにあります
In the End¦En el End¦No End¦Dans l'End¦Im Ende¦В Энде¦在末地¦エンドにあります
Maybe: the ground there decides¦Quizás: depende del terreno¦Talvez: depende do terreno¦Peut-être : selon le terrain¦Vielleicht: je nach Gelände¦Возможно: зависит от местности¦可能存在：取决于地形¦地形によってはありません
On the way! Close the menu to watch¦¡En camino! Cierra el menú para verlo¦A caminho! Feche o menu para ver¦En route ! Ferme le menu pour voir¦Unterwegs! Schließe das Menü zum Zusehen¦В пути! Закройте меню¦出发！关闭菜单即可观看¦出発！メニューを閉じてください
Pick structures, then click a place¦Elige estructuras y pulsa un lugar¦Escolha estruturas e clique em um lugar¦Choisis des structures, puis un lieu¦Bauwerke wählen, dann einen Ort anklicken¦Выберите строения, затем место¦选择结构，然后点击地点¦建造物を選び、場所をクリック
"""

# Used by the launcher (launcher/src/lang_table.rs)
LAUNCHER = """
{} playing with Yorune¦{} jugando con Yorune¦{} jogando com o Yorune¦{} jouent avec Yorune¦{} spielen mit Yorune¦Играют с Yorune: {}¦{} 人正在使用 Yorune¦{} 人が Yorune でプレイ中
{} live¦{} en vivo¦{} ao vivo¦{} en direct¦{} live¦{} в игре¦{} 人在线¦{} 人プレイ中
Everybody who has the game open with the client in it, counted anew every five minutes¦Todos los que tienen el juego abierto con el cliente, contados cada cinco minutos¦Todos que estão com o jogo aberto e o cliente nele, contados a cada cinco minutos¦Tous ceux dont le jeu est ouvert avec le client, recomptés toutes les cinq minutes¦Alle, die das Spiel mit dem Client offen haben, alle fünf Minuten neu gezählt¦Все, у кого открыта игра с клиентом, пересчёт каждые пять минут¦所有打开游戏并加载客户端的人，每五分钟重新统计¦クライアント入りでゲームを開いている人の数。5分ごとに数え直します
LIVE PLAYERS¦JUGADORES EN VIVO¦JOGADORES AO VIVO¦JOUEURS EN DIRECT¦LIVE-SPIELER¦ИГРОКИ СЕЙЧАС¦在线玩家¦プレイ中の人数
How many play with Yorune right now¦Cuántos juegan ahora con Yorune¦Quantos jogam agora com o Yorune¦Combien jouent avec Yorune en ce moment¦Wie viele gerade mit Yorune spielen¦Сколько человек сейчас играют с Yorune¦现在有多少人在使用 Yorune¦いま Yorune で遊んでいる人数
Counts you in while you play. No name and no account, only "one more"¦Te cuenta mientras juegas. Sin nombre ni cuenta, solo "uno más"¦Conta você enquanto joga. Sem nome nem conta, só "mais um"¦Te compte pendant que tu joues. Ni nom ni compte, juste "un de plus"¦Zählt dich mit, solange du spielst. Kein Name, kein Konto, nur "einer mehr"¦Считает и вас, пока вы играете. Без имени и аккаунта, только "ещё один"¦你游玩时也会计入。不含名字和账号，只是"多一人"¦プレイ中はあなたも数えます。名前もアカウントも送らず「一人増えた」だけ
YESTERDAY¦AYER¦ONTEM¦HIER¦GESTERN¦ВЧЕРА¦昨天¦昨日
{}, {} {}¦{}, {} {}¦{}, {} {}¦{} {} {}¦{}, {}. {}¦{}, {} {}¦周{}，{}日 {}¦{}、{}日 {}
All days¦Todos los días¦Todos os dias¦Tous les jours¦Alle Tage¦Все дни¦所有日期¦すべての日
Earlier¦Antes¦Antes¦Avant¦Früher¦Раньше¦更早¦前へ
Play time¦Tiempo de juego¦Tempo de jogo¦Temps de jeu¦Spielzeit¦Время игры¦游戏时间¦プレイ時間
THIS MONTH¦ESTE MES¦ESTE MÊS¦CE MOIS¦DIESER MONAT¦ЗА МЕСЯЦ¦本月¦この月
LONGEST DAY¦DÍA MÁS LARGO¦DIA MAIS LONGO¦RECORD D'UN JOUR¦LÄNGSTER TAG¦САМЫЙ ДОЛГИЙ ДЕНЬ¦最长一天¦最長の日
ALTOGETHER¦EN TOTAL¦NO TOTAL¦AU TOTAL¦INSGESAMT¦ВСЕГО¦总计¦合計
January¦enero¦janeiro¦janvier¦Januar¦январь¦1月¦1月
February¦febrero¦fevereiro¦février¦Februar¦февраль¦2月¦2月
March¦marzo¦março¦mars¦März¦март¦3月¦3月
April¦abril¦abril¦avril¦April¦апрель¦4月¦4月
May¦mayo¦maio¦mai¦Mai¦май¦5月¦5月
June¦junio¦junho¦juin¦Juni¦июнь¦6月¦6月
July¦julio¦julho¦juillet¦Juli¦июль¦7月¦7月
August¦agosto¦agosto¦août¦August¦август¦8月¦8月
September¦septiembre¦setembro¦septembre¦September¦сентябрь¦9月¦9月
October¦octubre¦outubro¦octobre¦Oktober¦октябрь¦10月¦10月
November¦noviembre¦novembro¦novembre¦November¦ноябрь¦11月¦11月
December¦diciembre¦dezembro¦décembre¦Dezember¦декабрь¦12月¦12月
Skins¦Skins¦Skins¦Skins¦Skins¦Скины¦皮肤¦スキン
Locker¦Armario¦Armário¦Casier¦Spind¦Шкафчик¦储物柜¦ロッカー
{} on¦{} puestos¦{} em uso¦{} portés¦{} angelegt¦Надето: {}¦已穿戴 {} 件¦{}個 装着中
Emote key: {}¦Tecla de gestos: {}¦Tecla de gestos: {}¦Touche des emotes : {}¦Emote-Taste: {}¦Клавиша эмоций: {}¦表情键:{}¦エモートキー: {}
From the front¦De frente¦De frente¦De face¦Von vorn¦Спереди¦从正面¦正面から
From behind¦Por detrás¦Por trás¦De dos¦Von hinten¦Сзади¦从背后¦後ろから
As it is¦Sin cambios¦Sem mudar¦Inchangée¦Unverändert¦Как есть¦保持不变¦そのまま
Emotes¦Gestos¦Gestos¦Emotes¦Emotes¦Эмоции¦表情¦エモート
Wings¦Alas¦Asas¦Ailes¦Flügel¦Крылья¦翅膀¦翼
Head¦Cabeza¦Cabeça¦Tête¦Kopf¦Голова¦头部¦頭
Tail¦Cola¦Cauda¦Queue¦Schweif¦Хвост¦尾巴¦しっぽ
Pet¦Mascota¦Mascote¦Compagnon¦Haustier¦Питомец¦宠物¦ペット
Aura¦Aura¦Aura¦Aura¦Aura¦Аура¦光环¦オーラ
Moves¦Movimientos¦Movimentos¦Mouvements¦Bewegungen¦Движения¦动作¦動き
Press it in the game, scroll or point at an emote, then click¦Púlsala en el juego, gira la rueda o apunta a un gesto y haz clic¦Aperte no jogo, role ou aponte para um gesto e clique¦Appuie dessus en jeu, fais défiler ou vise une emote, puis clique¦Im Spiel drücken, scrollen oder auf ein Emote zeigen, dann klicken¦Нажми в игре, прокрути или наведи на эмоцию и щёлкни¦在游戏中按下,滚动或指向一个表情,然后点击¦ゲーム内で押し、スクロールするかエモートを指してクリック
On the back¦En la espalda¦Nas costas¦Dans le dos¦Auf dem Rücken¦На спине¦背部¦背中
Face¦Cara¦Rosto¦Visage¦Gesicht¦Лицо¦面部¦顔
Hands¦Manos¦Mãos¦Mains¦Hände¦Руки¦手部¦手
Feet¦Pies¦Pés¦Pieds¦Füße¦Ноги¦脚部¦足
The second page: right click while the wheel is open¦La segunda página: clic derecho con la rueda abierta¦A segunda página: clique direito com a roda aberta¦La deuxième page : clic droit quand la roue est ouverte¦Die zweite Seite: Rechtsklick, während das Rad offen ist¦Вторая страница: правый клик при открытом колесе¦第二页:轮盘打开时点击右键¦2ページ目:ホイールを開いて右クリック
Nothing on¦Nada puesto¦Nada em uso¦Rien de porté¦Nichts angelegt¦Ничего не надето¦未穿戴¦何も装着していません
Point at something to try it on¦Apunta a algo para probarlo¦Aponte para algo para experimentar¦Vise quelque chose pour l'essayer¦Zeig auf etwas, um es anzuprobieren¦Наведи на вещь, чтобы примерить¦指向物品即可试穿¦指すと試着できます
Nothing¦Nada¦Nada¦Rien¦Nichts¦Ничего¦无¦なし
Players with Yorune see it on you. Press F5 in the game to see yourself.¦Los jugadores con Yorune te lo ven puesto. Pulsa F5 en el juego para verte.¦Quem usa Yorune vê em você. Aperte F5 no jogo para se ver.¦Les joueurs avec Yorune le voient sur toi. Appuie sur F5 en jeu pour te voir.¦Spieler mit Yorune sehen es an dir. Drück im Spiel F5, um dich zu sehen.¦Игроки с Yorune видят это на тебе. Нажми F5 в игре, чтобы увидеть себя.¦使用 Yorune 的玩家能看到你的装扮。在游戏中按 F5 可看到自己。¦Yorune を使う人にはあなたの姿が見えます。F5で自分を見られます。
Take it off the wheel¦Quitar de la rueda¦Tirar da roda¦Retirer de la roue¦Vom Rad nehmen¦Убрать с колеса¦从轮盘移除¦ホイールから外す
What you picked could not be saved¦No se pudo guardar tu selección¦Não foi possível salvar sua seleção¦Ton choix n'a pas pu être enregistré¦Deine Auswahl konnte nicht gespeichert werden¦Не удалось сохранить выбор¦无法保存你的选择¦選択を保存できませんでした
Import skin¦Importar skin¦Importar skin¦Importer un skin¦Skin laden¦Добавить скин¦导入皮肤¦スキンを追加
All skins¦Todas las skins¦Todas as skins¦Tous les skins¦Alle Skins¦Все скины¦全部皮肤¦スキン一覧
Pick a skin picture¦Elige una imagen de skin¦Escolha uma imagem de skin¦Choisis une image de skin¦Skin-Bild auswählen¦Выберите картинку скина¦选择皮肤图片¦スキン画像を選ぶ
{} is in your skins¦{} está en tus skins¦{} está nas suas skins¦{} est dans tes skins¦{} ist bei deinen Skins¦{} теперь среди ваших скинов¦{} 已加入你的皮肤¦{} をスキンに追加しました
Play once with Yorune, and your character shows up here¦Juega una vez con Yorune y tu personaje aparecerá aquí¦Jogue uma vez com o Yorune e seu personagem aparece aqui¦Joue une fois avec Yorune et ton personnage apparaîtra ici¦Spiel einmal mit Yorune, dann steht deine Figur hier¦Сыграйте один раз с Yorune, и ваш персонаж появится здесь¦用 Yorune 玩一次，你的角色就会出现在这里¦Yorune で一度遊ぶと、ここにキャラクターが出ます
Slim arms¦Brazos finos¦Braços finos¦Bras fins¦Schmale Arme¦Тонкие руки¦细手臂¦細い腕
Wide arms¦Brazos anchos¦Braços largos¦Bras larges¦Breite Arme¦Широкие руки¦粗手臂¦太い腕
The skin you wear in the game¦La skin que llevas en el juego¦A skin que você usa no jogo¦Le skin que tu portes en jeu¦Der Skin, den du im Spiel trägst¦Скин, который на вас в игре¦你在游戏中使用的皮肤¦ゲームで使っているスキン
Wear it now¦Ponértela ya¦Vestir agora¦Porter maintenant¦Jetzt tragen¦Надеть сейчас¦立即穿上¦今すぐ着る
Take it off¦Quitártela¦Tirar¦Enlever¦Ablegen¦Снять¦脱下¦外す
At once, also while you play¦Al instante, también mientras juegas¦Na hora, mesmo enquanto joga¦Tout de suite, même en jeu¦Sofort, auch während du spielst¦Сразу, даже во время игры¦立即生效,游玩时也可以¦プレイ中でもすぐ反映
For good, also without Yorune¦Para siempre, también sin Yorune¦De vez, também sem o Yorune¦Pour de bon, même sans Yorune¦Dauerhaft, auch ohne Yorune¦Насовсем, и без Yorune¦长期使用,没有 Yorune 也可以¦ずっと、Yorune なしでも
Other players see it¦Los demás la ven¦Os outros veem¦Les autres le voient¦Andere sehen ihn¦Другие видят его¦其他玩家可见¦他の人にも見える
Your own skin is back¦Tu skin ha vuelto¦Sua skin voltou¦Ton skin est de retour¦Dein eigener Skin ist zurück¦Ваш скин вернулся¦已恢复你自己的皮肤¦元のスキンに戻りました
It is on in the game¦Ya la llevas en el juego¦Já está no jogo¦Il est porté en jeu¦Er ist im Spiel an¦Он надет в игре¦已在游戏中穿上¦ゲームで着ています
Use in Minecraft¦Usar en Minecraft¦Usar no Minecraft¦Utiliser dans Minecraft¦In Minecraft nutzen¦Взять в Minecraft¦在 Minecraft 中使用¦Minecraft で使う
Minecraft opens and takes it. Then pick it there: Dressing Room, Classic Skins¦Minecraft se abre y la toma. Luego elígela allí: Vestidor, Skins clásicas¦O Minecraft abre e recebe. Depois escolha lá: Provador, Skins clássicas¦Minecraft s'ouvre et le prend. Choisis-le ensuite là-bas : Vestiaire, Skins classiques¦Minecraft öffnet sich und nimmt ihn. Dann dort auswählen: Umkleide, Klassische Skins¦Minecraft откроется и возьмёт его. Затем выберите его там: Гардеробная, Классические скины¦Minecraft 会打开并导入。然后在游戏的更衣室、经典皮肤中选择它¦Minecraft が開いて取り込みます。あとはドレッシングルームのクラシックスキンで選んでください
Drag to turn it, click to say hello¦Arrastra para girarlo, haz clic para saludar¦Arraste para girar, clique para dizer oi¦Fais glisser pour le tourner, clique pour saluer¦Ziehen dreht, Klicken grüßt¦Тяните, чтобы повернуть, щёлкните, чтобы поздороваться¦拖动旋转，点击打招呼¦ドラッグで回転、クリックであいさつ
From the game¦Del juego¦Do jogo¦Du jeu¦Aus dem Spiel¦Из игры¦来自游戏¦ゲームから
Take it out of the list¦Quitar de la lista¦Tirar da lista¦Retirer de la liste¦Aus der Liste nehmen¦Убрать из списка¦从列表中移除¦一覧から外す
Show it on the Play page¦Mostrarlo en la página Jugar¦Mostrar na página Jogar¦L'afficher sur la page Jouer¦Auf der Seite Spielen zeigen¦Показывать на странице «Играть»¦在开始页面显示¦プレイ画面に表示
You can also drop a skin picture onto the launcher¦También puedes soltar una imagen de skin en el launcher¦Você também pode soltar uma imagem de skin no launcher¦Tu peux aussi déposer une image de skin sur le lanceur¦Du kannst ein Skin-Bild auch auf den Launcher ziehen¦Картинку скина можно просто перетащить в лаунчер¦也可以把皮肤图片拖到启动器上¦スキン画像をランチャーに落としても追加できます
{} is in the folder Removed now¦{} está ahora en la carpeta Removed¦{} está agora na pasta Removed¦{} est maintenant dans le dossier Removed¦{} liegt jetzt im Ordner Removed¦{} теперь в папке Removed¦{} 现在在 Removed 文件夹中¦{} は Removed フォルダーに移しました
PLAYED TODAY¦JUGADO HOY¦JOGADO HOJE¦JOUÉ AUJOURD'HUI¦HEUTE GESPIELT¦СЫГРАНО СЕГОДНЯ¦今天已玩¦今日のプレイ時間
{} in seven days¦{} en siete días¦{} em sete dias¦{} en sept jours¦{} in sieben Tagen¦{} за семь дней¦七天共 {}¦7日間で {}
{} min¦{} min¦{} min¦{} min¦{} Min.¦{} мин¦{} 分钟¦{} 分
{} h {} min¦{} h {} min¦{} h {} min¦{} h {} min¦{} Std. {} Min.¦{} ч {} мин¦{} 小时 {} 分¦{} 時間 {} 分
Mo¦Lu¦Seg¦Lu¦Mo¦Пн¦一¦月
Tu¦Ma¦Ter¦Ma¦Di¦Вт¦二¦火
We¦Mi¦Qua¦Me¦Mi¦Ср¦三¦水
Th¦Ju¦Qui¦Je¦Do¦Чт¦四¦木
Fr¦Vi¦Sex¦Ve¦Fr¦Пт¦五¦金
Sa¦Sá¦Sáb¦Sa¦Sa¦Сб¦六¦土
Su¦Do¦Dom¦Di¦So¦Вс¦日¦日
That is not a PNG picture¦No es una imagen PNG¦Não é uma imagem PNG¦Ce n'est pas une image PNG¦Das ist kein PNG-Bild¦Это не картинка PNG¦这不是 PNG 图片¦PNG 画像ではありません
That is not a skin: it has to be 64 x 64, 64 x 32 or 128 x 128¦No es una skin: debe medir 64 x 64, 64 x 32 o 128 x 128¦Não é uma skin: precisa ter 64 x 64, 64 x 32 ou 128 x 128¦Ce n'est pas un skin : il doit faire 64 x 64, 64 x 32 ou 128 x 128¦Das ist kein Skin: er muss 64 x 64, 64 x 32 oder 128 x 128 groß sein¦Это не скин: нужен размер 64 x 64, 64 x 32 или 128 x 128¦这不是皮肤：尺寸须为 64 x 64、64 x 32 或 128 x 128¦スキンではありません：64 x 64、64 x 32、128 x 128 のみ使えます
That file is too big for a skin¦El archivo es demasiado grande para una skin¦O arquivo é grande demais para uma skin¦Ce fichier est trop gros pour un skin¦Die Datei ist zu groß für einen Skin¦Файл слишком велик для скина¦文件太大，不是皮肤¦スキンにしては大きすぎるファイルです
That file cannot be read¦No se puede leer el archivo¦Não dá para ler o arquivo¦Ce fichier est illisible¦Die Datei lässt sich nicht lesen¦Файл не читается¦无法读取该文件¦ファイルを読み込めません
The skin could not be saved¦No se pudo guardar la skin¦Não foi possível salvar a skin¦Le skin n'a pas pu être enregistré¦Der Skin konnte nicht gespeichert werden¦Не удалось сохранить скин¦无法保存皮肤¦スキンを保存できませんでした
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
{} is open, but this client isn't made for it¦{} está abierto, pero este cliente no es para él¦{} está aberto, mas este cliente não é para ele¦{} est ouvert, mais ce client n'est pas fait pour lui¦{} ist offen, aber dieser Client passt nicht dazu¦{}: игра открыта, но этот клиент не для неё¦{} 已打开，但此客户端不适用于它¦{}が起動中ですが、このクライアントは対応していません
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
Theme, colours, corners and lines¦Tema, colores, esquinas y líneas¦Tema, cores, cantos e linhas¦Thème, couleurs, coins et traits¦Thema, Farben, Ecken und Linien¦Тема, цвета, углы и линии¦主题、颜色、圆角和线条¦テーマ、色、角、線
Window¦Ventana¦Janela¦Fenêtre¦Fenster¦Окно¦窗口¦ウィンドウ
Size, full screen, always on top¦Tamaño, pantalla completa, siempre visible¦Tamanho, tela cheia, sempre visível¦Taille, plein écran, toujours devant¦Größe, Vollbild, immer vorn¦Размер, полный экран, поверх всех¦大小、全屏、置顶¦サイズ、全画面、常に手前
Language¦Idioma¦Idioma¦Langue¦Sprache¦Язык¦语言¦言語
For the launcher and the in-game menu¦Para el launcher y el menú del juego¦Para o launcher e o menu do jogo¦Pour le lanceur et le menu en jeu¦Für Launcher und Spielmenü¦Для лаунчера и меню в игре¦用于启动器和游戏内菜单¦ランチャーとゲーム内メニュー用
What she does, and where¦Qué hace y dónde¦O que ela faz, e onde¦Ce qu'elle fait, et où¦Was sie macht, und wo¦Что она делает и где¦她做什么、在哪里¦何をするか、どこにいるか
Starting the game¦Al iniciar el juego¦Ao iniciar o jogo¦Démarrage du jeu¦Spiel starten¦Запуск игры¦启动游戏¦ゲームの起動
Loading, waiting, and what comes after¦Cargar, esperar y lo que sigue¦Carregar, esperar e o que vem depois¦Chargement, attente et la suite¦Laden, warten und was danach kommt¦Загрузка, ожидание и что потом¦加载、等待以及之后¦読み込み、待ち時間、その後
News and updates¦Noticias y versiones¦Notícias e versões¦Actus et versions¦News und Updates¦Новости и версии¦新闻与更新¦ニュースと更新
Headlines and new versions¦Titulares y versiones nuevas¦Manchetes e versões novas¦Titres et nouvelles versions¦Schlagzeilen und neue Versionen¦Заголовки и новые версии¦头条和新版本¦見出しと新しい版
Own modules¦Módulos propios¦Módulos próprios¦Modules perso¦Eigene Module¦Свои модули¦自制模块¦自作モジュール
The ones you write yourself¦Los que escribes tú¦Os que você escreve¦Ceux que vous écrivez¦Die du selbst schreibst¦Те, что вы пишете сами¦你自己编写的¦自分で書いたもの
Files and backup¦Archivos y copia¦Arquivos e cópia¦Fichiers et copie¦Dateien und Sicherung¦Файлы и копия¦文件与备份¦ファイルとバックアップ
Folders, saving and starting over¦Carpetas, guardar y empezar de cero¦Pastas, salvar e recomeçar¦Dossiers, sauvegarde et remise à zéro¦Ordner, sichern und neu anfangen¦Папки, сохранение и сброс¦文件夹、保存和重置¦フォルダー、保存、初期化
On¦Sí¦Sim¦Oui¦An¦Вкл¦开¦オン
Off¦No¦Não¦Non¦Aus¦Выкл¦关¦オフ
Full screen¦Pantalla completa¦Tela cheia¦Plein écran¦Vollbild¦Полный экран¦全屏¦全画面
Welcome screen¦Pantalla de bienvenida¦Tela de boas-vindas¦Écran d'accueil¦Begrüßung¦Экран приветствия¦欢迎界面¦ようこそ画面
The first page a new launcher shows¦La primera página de un launcher nuevo¦A primeira página de um launcher novo¦La première page d'un nouveau lanceur¦Die erste Seite eines neuen Launchers¦Первая страница нового лаунчера¦新启动器显示的第一页¦最初に表示されるページ
Beside the tabs¦Junto a las pestañas¦Ao lado das abas¦À côté des onglets¦Neben den Reitern¦Рядом с вкладками¦标签旁边¦タブの横
She sits under the tabs and does what the page is about¦Se sienta bajo las pestañas y hace lo que trata la página¦Ela fica sob as abas e faz o que a página trata¦Elle est sous les onglets et suit le thème de la page¦Sie sitzt unter den Reitern und tut, worum es geht¦Сидит под вкладками и занята темой страницы¦她坐在标签下方，做与页面相关的事¦タブの下でページに合ったことをします
Falls asleep¦Se duerme¦Adormece¦S'endort¦Schläft ein¦Засыпает¦会睡着¦居眠りする
After a while without a mouse or a key¦Tras un rato sin ratón ni teclas¦Depois de um tempo sem mouse nem teclas¦Après un moment sans souris ni touche¦Nach einer Weile ohne Maus und Taste¦Если долго не трогать мышь и клавиши¦一段时间没有操作后¦しばらく操作がないとき
Put away after loading¦Minimizar tras cargar¦Minimizar após carregar¦Réduire après le chargement¦Nach dem Laden minimieren¦Свернуть после загрузки¦加载后最小化¦読み込み後に最小化
Makes this window small once Yorune is in the game¦Minimiza esta ventana cuando Yorune está en el juego¦Minimiza esta janela quando o Yorune está no jogo¦Réduit cette fenêtre une fois Yorune en jeu¦Minimiert dieses Fenster, sobald Yorune im Spiel ist¦Сворачивает окно, когда Yorune в игре¦Yorune 进入游戏后最小化此窗口¦Yorune が入ったらこの窓を最小化
First page¦Primera página¦Primeira página¦Première page¦Erste Seite¦Первая страница¦首页¦最初のページ
What you see when the launcher opens¦Lo que ves al abrir el launcher¦O que você vê ao abrir o launcher¦Ce que vous voyez à l'ouverture¦Was du beim Öffnen siehst¦Что видно при открытии¦打开启动器时显示的页面¦起動したときに見えるもの
Last one¦La última¦A última¦La dernière¦Die letzte¦Последняя¦上次的¦前回のもの
Headlines change¦Cambio de titulares¦Troca de manchetes¦Les titres changent¦Schlagzeilen wechseln¦Смена заголовков¦头条切换¦見出しの切り替え
How long each one stays¦Cuánto dura cada uno¦Quanto dura cada uma¦Durée de chacun¦Wie lange jede bleibt¦Сколько держится каждый¦每条显示多久¦表示する長さ
Never¦Nunca¦Nunca¦Jamais¦Nie¦Никогда¦从不¦しない
Fast¦Rápido¦Rápido¦Vite¦Schnell¦Быстро¦快¦速い
Slow¦Lento¦Lento¦Lent¦Langsam¦Медленно¦慢¦遅い
Headlines are about¦Titulares sobre¦Manchetes sobre¦Titres sur¦Schlagzeilen über¦О чём заголовки¦头条内容¦見出しの内容
The page always has everything¦La página siempre tiene todo¦A página sempre tem tudo¦La page contient toujours tout¦Die Seite hat immer alles¦На странице всегда есть всё¦页面始终包含全部¦ページには常に全部あります
UPDATES¦ACTUALIZACIONES¦ATUALIZAÇÕES¦MISES À JOUR¦UPDATES¦ОБНОВЛЕНИЯ¦更新¦更新
New versions of the launcher¦Versiones nuevas del launcher¦Versões novas do launcher¦Nouvelles versions du lanceur¦Neue Versionen des Launchers¦Новые версии лаунчера¦启动器的新版本¦ランチャーの新しい版
How often¦Cada cuánto¦Com que frequência¦À quelle fréquence¦Wie oft¦Как часто¦频率¦頻度
Asking GitHub for the newest version¦Preguntar a GitHub por la última versión¦Perguntar ao GitHub pela última versão¦Demander la dernière version à GitHub¦GitHub nach der neuesten Version fragen¦Спрашивать GitHub о новой версии¦向 GitHub 查询最新版本¦GitHub に最新版を確認
10 min¦10 min¦10 min¦10 min¦10 Min.¦10 мин¦10 分钟¦10分
30 min¦30 min¦30 min¦30 min¦30 Min.¦30 мин¦30 分钟¦30分
2 h¦2 h¦2 h¦2 h¦2 Std.¦2 ч¦2 小时¦2時間
Use my own modules¦Usar mis módulos¦Usar meus módulos¦Utiliser mes modules¦Eigene Module benutzen¦Использовать свои модули¦使用自制模块¦自作モジュールを使う
Puts the ones from the Create page into the client¦Pone los de la página Crear en el cliente¦Coloca os da página Criar no cliente¦Met ceux de la page Créer dans le client¦Bringt die von der Seite Erstellen in den Client¦Добавляет модули со страницы «Создать» в клиент¦把"创建"页面的模块放进客户端¦「作成」のものをクライアントに入れます
Letters in the editor¦Letra del editor¦Letra do editor¦Lettres de l'éditeur¦Schrift im Editor¦Шрифт редактора¦编辑器字体¦エディターの文字
How big your code is written¦El tamaño de tu código¦O tamanho do seu código¦La taille de votre code¦Wie groß dein Code ist¦Размер вашего кода¦代码的字号¦コードの大きさ
Small¦Pequeño¦Pequeno¦Petit¦Klein¦Мелкий¦小¦小
Big¦Grande¦Grande¦Grand¦Groß¦Крупный¦大¦大
Help beside the editor¦Ayuda junto al editor¦Ajuda ao lado do editor¦Aide à côté de l'éditeur¦Hilfe neben dem Editor¦Помощь рядом с редактором¦编辑器旁的帮助¦エディター横のヘルプ
Everything a module can do, one click away¦Todo lo que puede hacer un módulo, a un clic¦Tudo o que um módulo faz, a um clique¦Tout ce qu'un module sait faire, en un clic¦Alles, was ein Modul kann, mit einem Klick¦Всё, что умеет модуль, в один клик¦模块的所有功能，一键可用¦モジュールの機能をワンクリックで
Write one¦Escribir uno¦Escrever um¦En écrire un¦Eins schreiben¦Написать свой¦写一个¦書いてみる
Opens the Create page¦Abre la página Crear¦Abre a página Criar¦Ouvre la page Créer¦Öffnet die Seite Erstellen¦Открывает страницу «Создать»¦打开"创建"页面¦「作成」ページを開きます
Create¦Crear¦Criar¦Créer¦Erstellen¦Создать¦创建¦作成
Tabs¦Pestañas¦Abas¦Onglets¦Reiter¦Вкладки¦标签¦タブ
Where you switch between the pages¦Donde cambias de página¦Onde você troca de página¦Là où l'on change de page¦Wo du die Seiten wechselst¦Где переключаются страницы¦切换页面的位置¦ページを切り替える場所
F11, or twice quickly on the top edge¦F11, o doble clic en el borde superior¦F11, ou duplo clique na borda de cima¦F11, ou double clic sur le bord du haut¦F11 oder Doppelklick auf den oberen Rand¦F11 или двойной щелчок по верхнему краю¦F11，或双击顶部边缘¦F11、または上端をダブルクリック
Window size¦Tamaño de ventana¦Tamanho da janela¦Taille de la fenêtre¦Fenstergröße¦Размер окна¦窗口大小¦ウィンドウサイズ
Ctrl and + or -, or pull at any edge¦Ctrl y + o -, o tira de un borde¦Ctrl e + ou -, ou puxe uma borda¦Ctrl et + ou -, ou tirez un bord¦Strg und + oder -, oder am Rand ziehen¦Ctrl и + или -, или тяните за край¦Ctrl 加 + 或 -，或拖动边缘¦Ctrl と + か -、または端を引く
Size of everything¦Tamaño de todo¦Tamanho de tudo¦Taille de tout¦Größe von allem¦Размер всего¦整体大小¦全体の大きさ
Words, buttons and pictures, as far as they fit¦Textos, botones e imágenes, hasta donde caben¦Textos, botões e imagens, até onde cabem¦Textes, boutons et images, tant que ça tient¦Wörter, Knöpfe und Bilder, soweit sie passen¦Текст, кнопки и картинки, пока помещаются¦文字、按钮和图片，以放得下为限¦文字、ボタン、絵（入る範囲で）
Bigger¦Mayor¦Maior¦Plus grand¦Größer¦Крупнее¦更大¦より大
Biggest¦Máximo¦Máximo¦Maximum¦Am größten¦Самый крупный¦最大¦最大
Open in full screen¦Abrir en pantalla completa¦Abrir em tela cheia¦Ouvrir en plein écran¦Im Vollbild öffnen¦Открывать на весь экран¦以全屏打开¦全画面で開く
Every time the launcher starts¦Cada vez que se abre el launcher¦Sempre que o launcher abre¦À chaque démarrage du lanceur¦Bei jedem Start des Launchers¦При каждом запуске лаунчера¦每次启动时¦起動するたび
Remember the size¦Recordar el tamaño¦Lembrar o tamanho¦Retenir la taille¦Größe merken¦Запоминать размер¦记住大小¦サイズを覚える
Opens as big as it was closed¦Se abre como se cerró¦Abre como foi fechado¦S'ouvre comme il a été fermé¦Öffnet so groß, wie er geschlossen wurde¦Открывается таким, каким закрыли¦以关闭时的大小打开¦閉じたときの大きさで開きます
Always on top¦Siempre visible¦Sempre visível¦Toujours devant¦Immer im Vordergrund¦Поверх всех окон¦始终置顶¦常に手前
Stays in front of other windows¦Queda delante de otras ventanas¦Fica na frente das outras janelas¦Reste devant les autres fenêtres¦Bleibt vor anderen Fenstern¦Остаётся перед другими окнами¦保持在其他窗口前面¦他のウィンドウの前に出ます
Open¦Abrir¦Abrir¦Ouvrir¦Öffnen¦Открыть¦打开¦開く
FOLDERS¦CARPETAS¦PASTAS¦DOSSIERS¦ORDNER¦ПАПКИ¦文件夹¦フォルダー
Data folder¦Carpeta de datos¦Pasta de dados¦Dossier des données¦Datenordner¦Папка данных¦数据文件夹¦データフォルダー
Everything Yorune keeps on this computer¦Todo lo que Yorune guarda en este equipo¦Tudo o que o Yorune guarda neste computador¦Tout ce que Yorune garde sur cet ordinateur¦Alles, was Yorune auf diesem Computer speichert¦Всё, что Yorune хранит на этом компьютере¦Yorune 保存在此电脑上的全部内容¦Yorune がこのPCに保存するもの
Module settings¦Ajustes de módulos¦Ajustes dos módulos¦Réglages des modules¦Moduleinstellungen¦Настройки модулей¦模块设置¦モジュールの設定
What is on in the game, and how¦Qué está activo en el juego y cómo¦O que está ligado no jogo, e como¦Ce qui est activé en jeu, et comment¦Was im Spiel an ist, und wie¦Что включено в игре и как¦游戏中开启的内容及其设置¦ゲームで何がどうオンか
My modules¦Mis módulos¦Meus módulos¦Mes modules¦Meine Module¦Мои модули¦我的模块¦自分のモジュール
The ones you wrote, as text files¦Los que escribiste, como archivos de texto¦Os que você escreveu, como arquivos de texto¦Ceux que vous avez écrits, en fichiers texte¦Die du geschrieben hast, als Textdateien¦Написанные вами, в виде текстовых файлов¦你编写的模块，文本文件¦自分で書いたもの（テキスト）
What happened, for finding problems¦Lo que pasó, para encontrar problemas¦O que aconteceu, para achar problemas¦Ce qui s'est passé, pour trouver les problèmes¦Was geschah, um Fehler zu finden¦Что произошло, для поиска проблем¦发生过的事，便于排查问题¦起きたこと（問題を探すため）
BACKUP¦COPIA¦CÓPIA¦SAUVEGARDE¦SICHERUNG¦КОПИЯ¦备份¦バックアップ
Save the launcher's settings¦Guardar los ajustes del launcher¦Salvar os ajustes do launcher¦Sauver les réglages du lanceur¦Einstellungen des Launchers sichern¦Сохранить настройки лаунчера¦保存启动器设置¦ランチャーの設定を保存
Into a file you can keep or take along¦En un archivo que puedes guardar o llevar¦Em um arquivo para guardar ou levar¦Dans un fichier à garder ou emporter¦In eine Datei zum Behalten oder Mitnehmen¦В файл, который можно взять с собой¦存入可保留或带走的文件¦持ち運べるファイルに
Save¦Guardar¦Salvar¦Sauver¦Sichern¦Сохранить¦保存¦保存
Saved¦Guardado¦Salvo¦Sauvé¦Gesichert¦Сохранено¦已保存¦保存しました
Load them again¦Cargarlos de nuevo¦Carregá-los de novo¦Les recharger¦Wieder laden¦Загрузить их снова¦重新载入¦読み込み直す
From a file that was saved here¦Desde un archivo guardado aquí¦De um arquivo salvo aqui¦Depuis un fichier sauvé ici¦Aus einer hier gesicherten Datei¦Из файла, сохранённого здесь¦从此处保存的文件¦ここで保存したファイルから
Load¦Cargar¦Carregar¦Charger¦Laden¦Загрузить¦载入¦読み込む
These are not the launcher's settings¦Estos no son los ajustes del launcher¦Estes não são os ajustes do launcher¦Ce ne sont pas les réglages du lanceur¦Das sind nicht die Einstellungen des Launchers¦Это не настройки лаунчера¦这不是启动器的设置¦ランチャーの設定ではありません
Start over¦Empezar de cero¦Recomeçar¦Remettre à zéro¦Neu anfangen¦Начать заново¦重新开始¦最初から
Everything in Settings as it was when it was new¦Todo en Ajustes como al principio¦Tudo em Ajustes como no início¦Tous les réglages comme au début¦Alle Einstellungen wie am Anfang¦Все настройки как в начале¦所有设置恢复初始状态¦設定をすべて最初の状態に
Everything is as new¦Todo está como nuevo¦Tudo está como novo¦Tout est comme neuf¦Alles ist wie neu¦Всё как новое¦已全部恢复¦最初の状態に戻りました
Offsets¦Offsets¦Offsets¦Offsets¦Offsets¦Смещения¦偏移量¦オフセット
How it works¦Cómo funciona¦Como funciona¦Comment ça marche¦So geht's¦Как это работает¦使用说明¦使い方
New¦Nuevo¦Novo¦Nouveau¦Neu¦Новый¦新建¦新規
1 thing to fix¦1 cosa por arreglar¦1 coisa para corrigir¦1 chose à corriger¦1 Fehler¦1 ошибка¦1 处需要修改¦直すところが1つ
{} things to fix¦{} cosas por arreglar¦{} coisas para corrigir¦{} choses à corriger¦{} Fehler¦Ошибок: {}¦{} 处需要修改¦直すところが{}つ
Fine, but own modules are switched off in Settings¦Bien, pero los módulos propios están apagados en Ajustes¦Certo, mas os módulos próprios estão desligados nos Ajustes¦Correct, mais les modules perso sont coupés dans Réglages¦Gut, aber eigene Module sind in den Optionen aus¦Готово, но свои модули выключены в настройках¦没问题，但设置中已关闭自制模块¦問題なし。ただし設定で自作モジュールがオフ
Running in your game¦Funciona en tu juego¦Funcionando no seu jogo¦Actif dans votre jeu¦Läuft in deinem Spiel¦Работает в игре¦正在游戏中运行¦ゲームで動作中
Stopped in line {}¦Se detuvo en la línea {}¦Parou na linha {}¦Arrêté à la ligne {}¦In Zeile {} gestoppt¦Остановлен в строке {}¦在第 {} 行停止¦{}行目で停止
Fine. It shows up when you load the client again¦Bien. Aparece al cargar el cliente otra vez¦Certo. Aparece ao carregar o cliente de novo¦Correct. Visible au prochain chargement du client¦Gut. Erscheint, wenn du den Client neu lädst¦Готово. Появится после новой загрузки клиента¦没问题。重新加载客户端后出现¦問題なし。読み込み直すと現れます
Fine. It is in the menu the next time you play¦Bien. Estará en el menú la próxima vez¦Certo. Estará no menu na próxima vez¦Correct. Dans le menu à la prochaine partie¦Gut. Beim nächsten Spielen im Menü¦Готово. Будет в меню при следующей игре¦没问题。下次游戏时会出现在菜单中¦問題なし。次に遊ぶときメニューに出ます
Really delete it?¦¿Borrarlo de verdad?¦Apagar mesmo?¦Vraiment supprimer ?¦Wirklich löschen?¦Точно удалить?¦确定删除？¦本当に削除？
Delete¦Borrar¦Apagar¦Supprimer¦Löschen¦Удалить¦删除¦削除
Copy it all¦Copiar todo¦Copiar tudo¦Tout copier¦Alles kopieren¦Копировать всё¦全部复制¦全部コピー
Line {}:¦Línea {}:¦Linha {}:¦Ligne {} :¦Zeile {}:¦Строка {}:¦第 {} 行：¦{}行目:
What print writes shows up here while you play.¦Lo que escribe print aparece aquí mientras juegas.¦O que print escreve aparece aqui enquanto você joga.¦Ce que print écrit s'affiche ici pendant le jeu.¦Was print schreibt, steht hier, während du spielst.¦Здесь появляется то, что пишет print во время игры.¦游戏时 print 的输出会显示在这里。¦遊んでいる間、print の内容がここに出ます。
VALUES¦VALORES¦VALORES¦VALEURS¦WERTE¦ЗНАЧЕНИЯ¦数值¦値
WHAT IT CAN DO¦LO QUE PUEDE HACER¦O QUE PODE FAZER¦CE QU'IL SAIT FAIRE¦WAS ES KANN¦ЧТО ОН УМЕЕТ¦可用功能¦できること
OFFSETS¦OFFSETS¦OFFSETS¦OFFSETS¦OFFSETS¦СМЕЩЕНИЯ¦偏移量¦オフセット
Begin with one of these. Each one works as it is.¦Empieza con uno de estos. Todos funcionan tal cual.¦Comece com um destes. Todos funcionam como estão.¦Commencez par l'un d'eux. Chacun marche tel quel.¦Fang mit einem davon an. Jedes läuft so, wie es ist.¦Начните с одного из них. Каждый уже работает.¦从其中一个开始，每个都可直接使用。¦どれかから始めましょう。そのまま動きます。
Empty¦Vacío¦Vazio¦Vide¦Leer¦Пустой¦空白¦空
Take a file someone gave you¦Usar un archivo que te dieron¦Usar um arquivo que te deram¦Prendre un fichier reçu¦Eine Datei von jemandem nehmen¦Взять чужой файл¦使用别人给你的文件¦もらったファイルを使う
Open the folder¦Abrir la carpeta¦Abrir a pasta¦Ouvrir le dossier¦Ordner öffnen¦Открыть папку¦打开文件夹¦フォルダーを開く
{} modules are the most. Delete one first.¦{} módulos es el máximo. Borra uno antes.¦{} módulos é o máximo. Apague um antes.¦{} modules au plus. Supprimez-en un d'abord.¦{} Module sind das Höchste. Lösche erst eins.¦Не больше {} модулей. Сначала удалите один.¦最多 {} 个模块，请先删除一个。¦最大{}個です。先に1つ削除してください。
A module can read and change the game's memory, but not your files or the internet. Read what someone else wrote before you use it.¦Un módulo puede leer y cambiar la memoria del juego, pero no tus archivos ni internet. Lee lo que escribió otra persona antes de usarlo.¦Um módulo pode ler e mudar a memória do jogo, mas não seus arquivos nem a internet. Leia o que outra pessoa escreveu antes de usar.¦Un module peut lire et modifier la mémoire du jeu, mais ni vos fichiers ni internet. Lisez ce qu'un autre a écrit avant de l'utiliser.¦Ein Modul kann den Speicher des Spiels lesen und ändern, aber nicht deine Dateien oder das Internet. Lies fremde Module, bevor du sie benutzt.¦Модуль может читать и менять память игры, но не ваши файлы и не интернет. Прочтите чужой модуль, прежде чем использовать.¦模块可以读取和修改游戏内存，但不能访问你的文件或网络。使用别人的模块前请先阅读。¦モジュールはゲームのメモリを読み書きできますが、ファイルやネットには触れません。他人のものは使う前に読んでください。
The chosen client has no list of offsets¦El cliente elegido no tiene lista de offsets¦O cliente escolhido não tem lista de offsets¦Le client choisi n'a pas de liste d'offsets¦Der gewählte Client hat keine Offset-Liste¦У выбранного клиента нет списка смещений¦所选客户端没有偏移量列表¦選んだクライアントに一覧がありません
Name, number, meaning or module...¦Nombre, número, significado o módulo...¦Nome, número, significado ou módulo...¦Nom, nombre, sens ou module...¦Name, Zahl, Bedeutung oder Modul...¦Имя, число, смысл или модуль...¦名称、数字、含义或模块…¦名前、数字、意味、モジュール...
{} values¦{} valores¦{} valores¦{} valeurs¦{} Werte¦Значений: {}¦{} 个数值¦{}個の値
Minecraft {}¦Minecraft {}¦Minecraft {}¦Minecraft {}¦Minecraft {}¦Minecraft {}¦Minecraft {}¦Minecraft {}
Nothing like that¦Nada parecido¦Nada parecido¦Rien de tel¦Nichts dergleichen¦Ничего похожего¦没有匹配项¦見つかりません
Not certain¦No es seguro¦Não é certo¦Pas certain¦Nicht sicher¦Не точно¦不确定¦不確か
Everything needs it¦Todo lo necesita¦Tudo precisa dele¦Tout en dépend¦Alles braucht es¦Нужно всему¦全局必需¦全体に必要
Copy the number¦Copiar el número¦Copiar o número¦Copier le nombre¦Zahl kopieren¦Копировать число¦复制数字¦数字をコピー
Copy the name¦Copiar el nombre¦Copiar o nome¦Copier le nom¦Name kopieren¦Копировать имя¦复制名称¦名前をコピー
Use in my module¦Usar en mi módulo¦Usar no meu módulo¦Utiliser dans mon module¦In mein Modul einfügen¦Вставить в мой модуль¦用于我的模块¦自分のモジュールで使う
Copied {}¦Copiado {}¦Copiado {}¦Copié {}¦{} kopiert¦Скопировано: {}¦已复制 {}¦{} をコピーしました
IN YOUR MODULE¦EN TU MÓDULO¦NO SEU MÓDULO¦DANS VOTRE MODULE¦IN DEINEM MODUL¦В ВАШЕМ МОДУЛЕ¦在你的模块中¦モジュールでは
USED BY¦LO USA¦USADO POR¦UTILISÉ PAR¦BENUTZT VON¦ИСПОЛЬЗУЮТ¦使用者¦使っているもの
The client itself, and with it every module¦El propio cliente, y con él todos los módulos¦O próprio cliente, e com ele todos os módulos¦Le client lui-même, donc chaque module¦Der Client selbst, und damit jedes Modul¦Сам клиент, а с ним и все модули¦客户端本身，因此所有模块都需要¦クライアント本体、つまり全モジュール
The client itself¦El propio cliente¦O próprio cliente¦Le client lui-même¦Der Client selbst¦Сам клиент¦客户端本身¦クライアント本体
A module in one minute¦Un módulo en un minuto¦Um módulo em um minuto¦Un module en une minute¦Ein Modul in einer Minute¦Модуль за минуту¦一分钟写模块¦1分でモジュール
First its name and its settings, then what happens when. This one jumps higher:¦Primero su nombre y sus ajustes, luego qué pasa y cuándo. Este salta más alto:¦Primeiro o nome e os ajustes, depois o que acontece e quando. Este pula mais alto:¦D'abord son nom et ses réglages, puis ce qui arrive et quand. Celui-ci saute plus haut :¦Erst Name und Einstellungen, dann was wann passiert. Dieses springt höher:¦Сначала имя и настройки, потом что и когда происходит. Этот прыгает выше:¦先写名称和设置，再写何时做什么。这个会跳得更高：¦まず名前と設定、次にいつ何をするか。これは高く跳びます:
It is saved and checked while you write. When it is fine, it shows up in the game's menu like every other module: switch it on, give it a key, change its settings.¦Se guarda y se revisa mientras escribes. Si está bien, aparece en el menú del juego como los demás: actívalo, dale una tecla, cambia sus ajustes.¦É salvo e verificado enquanto você escreve. Quando está certo, aparece no menu do jogo como os outros: ligue, escolha uma tecla, mude os ajustes.¦Il est sauvé et vérifié pendant que vous écrivez. S'il est correct, il apparaît dans le menu du jeu comme les autres : activez-le, donnez-lui une touche, réglez-le.¦Es wird beim Schreiben gespeichert und geprüft. Ist es gut, steht es im Spielmenü wie jedes andere: einschalten, Taste geben, einstellen.¦Сохраняется и проверяется, пока вы пишете. Если всё верно, появляется в меню игры, как и другие: включите, назначьте клавишу, настройте.¦编写时会自动保存并检查。没有问题就会像其他模块一样出现在游戏菜单中：可开关、设按键、改设置。¦書いている間に保存と確認をします。問題なければ他と同じくゲームのメニューに出ます。オンにし、キーを決め、設定できます。
When things happen¦Cuándo pasan las cosas¦Quando as coisas acontecem¦Quand les choses arrivent¦Wann etwas passiert¦Когда что происходит¦何时执行¦いつ動くか
20 times a second. Most things belong here.¦20 veces por segundo. Casi todo va aquí.¦20 vezes por segundo. Quase tudo fica aqui.¦20 fois par seconde. Presque tout va ici.¦20-mal pro Sekunde. Das meiste gehört hierher.¦20 раз в секунду. Почти всё здесь.¦每秒 20 次，大多数内容写在这里。¦1秒に20回。ほとんどはここです。
For every picture on the screen: text and box.¦En cada imagen de la pantalla: text y box.¦A cada imagem da tela: text e box.¦À chaque image à l'écran : text et box.¦Bei jedem Bild auf dem Schirm: text und box.¦Для каждого кадра: text и box.¦每一帧画面：text 和 box。¦画面が描かれるたび: text と box。
Before the game reads your movement keys, so you can change them.¦Antes de que el juego lea tus teclas de movimiento, para cambiarlas.¦Antes de o jogo ler suas teclas de movimento, para mudá-las.¦Avant que le jeu lise vos touches de mouvement, pour les changer.¦Bevor das Spiel deine Bewegungstasten liest, damit du sie ändern kannst.¦До того как игра прочтёт клавиши движения, чтобы их изменить.¦在游戏读取移动按键之前，可以修改它们。¦移動キーが読まれる前。変更できます。
When you hit someone. target is who.¦Cuando golpeas a alguien. target es quién.¦Quando você acerta alguém. target é quem.¦Quand vous frappez quelqu'un. target dit qui.¦Wenn du jemanden schlägst. target ist wer.¦Когда вы бьёте кого-то. target говорит кого.¦当你击中某个对象时，target 就是它。¦誰かを殴ったとき。target がその相手。
Once, when it is switched on.¦Una vez, al activarlo.¦Uma vez, ao ligar.¦Une fois, à l'activation.¦Einmal beim Einschalten.¦Один раз при включении.¦开启时执行一次。¦オンにしたとき1回。
Once, when it is switched off.¦Una vez, al apagarlo.¦Uma vez, ao desligar.¦Une fois, à l'arrêt.¦Einmal beim Ausschalten.¦Один раз при выключении.¦关闭时执行一次。¦オフにしたとき1回。
Choices and loops¦Decisiones y repeticiones¦Escolhas e repetições¦Choix et boucles¦Entscheidungen und Schleifen¦Условия и повторы¦判断与循环¦分岐とくり返し
A value you name yourself, like y, keeps its number until the module is switched off.¦Un valor con nombre propio, como y, guarda su número hasta apagar el módulo.¦Um valor com nome seu, como y, guarda o número até desligar o módulo.¦Une valeur que vous nommez, comme y, garde son nombre jusqu'à l'arrêt du module.¦Ein Wert mit eigenem Namen, wie y, behält seine Zahl, bis das Modul ausgeht.¦Своё значение, например y, хранит число, пока модуль не выключат.¦你自己命名的值（如 y）会保留到模块关闭。¦自分で名付けた値（y など）はオフにするまで残ります。
Memory and offsets¦Memoria y offsets¦Memória e offsets¦Mémoire et offsets¦Speicher und Offsets¦Память и смещения¦内存与偏移量¦メモリとオフセット
An offset says how far into something a value is. Always write offset("name") instead of the number: then your module still works when the client is made for a new version of Minecraft.¦Un offset dice a qué distancia está un valor dentro de algo. Escribe siempre offset("name") en vez del número: así tu módulo seguirá funcionando con una versión nueva de Minecraft.¦Um offset diz a que distância um valor está dentro de algo. Escreva sempre offset("name") em vez do número: assim seu módulo continua funcionando numa versão nova do Minecraft.¦Un offset dit où se trouve une valeur dans quelque chose. Écrivez toujours offset("name") et non le nombre : votre module marchera encore avec une nouvelle version de Minecraft.¦Ein Offset sagt, wie weit drin ein Wert liegt. Schreib immer offset("name") statt der Zahl: Dann läuft dein Modul auch mit einer neuen Minecraft-Version.¦Смещение говорит, где внутри чего-то лежит значение. Пишите offset("name") вместо числа: тогда модуль будет работать и с новой версией Minecraft.¦偏移量表示数值在对象中的位置。请始终写 offset("name") 而不是数字，这样客户端更新到新版 Minecraft 后模块仍可使用。¦オフセットは値がどこにあるかを示します。数字ではなく必ず offset("name") と書けば、新しい Minecraft でも動きます。
A wrong address stops your module and says in which line. It does not crash the game. Writing wrong numbers to right addresses can, so try new things in a test world.¦Una dirección errónea detiene tu módulo y dice en qué línea. No cierra el juego. Escribir números erróneos en direcciones correctas sí puede, así que prueba en un mundo de pruebas.¦Um endereço errado para o módulo e diz em qual linha. Não fecha o jogo. Escrever números errados em endereços certos pode, então teste num mundo de testes.¦Une mauvaise adresse arrête le module et dit à quelle ligne, sans planter le jeu. De mauvais nombres à de bonnes adresses peuvent le faire : essayez dans un monde de test.¦Eine falsche Adresse stoppt dein Modul und nennt die Zeile, ohne Absturz. Falsche Zahlen an richtigen Adressen können abstürzen lassen, also probier Neues in einer Testwelt.¦Неверный адрес остановит модуль и укажет строку, игра не упадёт. Неверные числа по верным адресам могут её уронить, поэтому пробуйте в тестовом мире.¦错误的地址会停止模块并指出行号，不会让游戏崩溃。向正确地址写入错误数字则可能崩溃，请先在测试世界尝试。¦間違ったアドレスは行番号を示して止まるだけで、落ちません。正しい場所に変な数字を書くと落ちることがあるので、テスト用の世界で試してください。
Everything it can do¦Todo lo que puede hacer¦Tudo o que pode fazer¦Tout ce qu'il sait faire¦Alles, was es kann¦Всё, что он умеет¦全部功能¦できることのすべて
Every value¦Todos los valores¦Todos os valores¦Toutes les valeurs¦Alle Werte¦Все значения¦全部数值¦すべての値
Just the beginning¦Solo el comienzo¦Só o começo¦Juste le début¦Nur der Anfang¦Только начало¦只有开头¦始まりだけ
High jump¦Salto alto¦Salto alto¦Saut en hauteur¦Hochsprung¦Высокий прыжок¦高跳¦ハイジャンプ
Settings, a key and your speed¦Ajustes, una tecla y tu velocidad¦Ajustes, uma tecla e sua velocidade¦Réglages, une touche et votre vitesse¦Einstellungen, eine Taste und dein Tempo¦Настройки, клавиша и скорость¦设置、按键和速度¦設定、キー、速さ
Status bar¦Barra de estado¦Barra de status¦Barre d'état¦Statusleiste¦Панель состояния¦状态栏¦ステータスバー
Draw on the screen¦Dibuja en la pantalla¦Desenhe na tela¦Dessiner à l'écran¦Auf den Bildschirm zeichnen¦Рисование на экране¦在屏幕上绘制¦画面に描く
Fight helper¦Ayuda de combate¦Ajuda de combate¦Aide au combat¦Kampfhilfe¦Помощник в бою¦战斗助手¦戦闘の助け
Find someone and hit back¦Encuentra a alguien y golpea¦Encontre alguém e revide¦Trouver quelqu'un et frapper¦Jemanden finden und zuschlagen¦Найти цель и ударить¦寻找目标并攻击¦相手を見つけて攻撃
Block alarm¦Alarma de bloques¦Alarme de blocos¦Alarme de blocs¦Blockalarm¦Тревога по блокам¦方块警报¦ブロック警報
Look at the blocks around you¦Mira los bloques a tu alrededor¦Veja os blocos ao redor¦Regarder les blocs autour de vous¦Die Blöcke um dich ansehen¦Смотрит на блоки вокруг¦查看周围的方块¦まわりのブロックを見る
Auto torch count¦Contador de antorchas¦Contador de tochas¦Compteur de torches¦Fackelzähler¦Счёт факелов¦火把计数¦たいまつの数
Your inventory, every few seconds¦Tu inventario, cada pocos segundos¦Seu inventário, a cada poucos segundos¦Votre inventaire, toutes les quelques secondes¦Dein Inventar, alle paar Sekunden¦Инвентарь каждые несколько секунд¦每隔几秒检查物品栏¦数秒ごとに持ち物を確認
Straight walk¦Caminar recto¦Andar reto¦Marche droite¦Geradeaus laufen¦Идти прямо¦直线行走¦まっすぐ歩く
Change your movement keys¦Cambia tus teclas de movimiento¦Mude suas teclas de movimento¦Changer vos touches de mouvement¦Deine Bewegungstasten ändern¦Меняет клавиши движения¦修改移动按键¦移動キーを変える
Read the game's memory yourself¦Lee tú mismo la memoria del juego¦Leia você mesmo a memória do jogo¦Lire soi-même la mémoire du jeu¦Den Speicher des Spiels selbst lesen¦Читать память игры самому¦自己读取游戏内存¦ゲームのメモリを自分で読む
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
             "static const char g_tr_blob[] __attribute__((section(\".seedw\"))) ="]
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
