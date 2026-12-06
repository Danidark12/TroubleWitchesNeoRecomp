# English menu text -> (Japanese, French). Generates src/twneo_menu_lang.cpp.
T = {
"Off": ("オフ", "Désactivé"),
"English": ("英語", "Anglais"),
"Japanese": ("日本語", "Japonais"),
"French": ("フランス語", "Français"),
"Language": ("言語", "Langue"),
"Language of this menu.": ("このメニューの言語。", "Langue de ce menu."),
"Show this menu at startup": ("起動時にこのメニューを表示", "Afficher ce menu au démarrage"),
"Opens this menu before the game starts. In the game, F1 or L3 + R3 always opens it.":
 ("ゲーム開始前にこのメニューを開きます。ゲーム中はいつでも F1 または L3 + R3 で開けます。",
  "Ouvre ce menu avant le lancement du jeu. En jeu, F1 ou L3 + R3 l'ouvre toujours."),
"Yes": ("はい", "Oui"),
"No": ("いいえ", "Non"),
"Skip logos": ("ロゴをスキップ", "Passer les logos"),
"Skips the logos at startup: the game opens on the \"PRESS START\" screen.":
 ("起動時のロゴをスキップし、「PRESS START」画面から始めます。",
  "Passe les logos au démarrage : le jeu s'ouvre sur l'écran « PRESS START »."),
"Game language": ("ゲームの言語", "Langue du jeu"),
"Language of the game's text and story. Translation mods installed in game\\mods also show up here.":
 ("ゲーム内のテキストとストーリーの言語。game\\mods に入れた翻訳MODもここに表示されます。",
  "Langue des textes et de l'histoire du jeu. Les traductions installées dans game\\mods apparaissent aussi ici."),
"Keyboard plays as": ("キーボードの担当", "Le clavier joue en tant que"),
"For local co-op: Player 1 uses the first controller; Player 2 uses the second controller or, if set here, the keyboard. With Player 1, keyboard and first controller both control Player 1.":
 ("ローカル協力プレイ用：1P は1台目のコントローラー、2P は2台目のコントローラー、またはここで選んだ場合はキーボードを使います。「1P」ではキーボードと1台目のコントローラーの両方で 1P を操作します。",
  "Pour la coop locale : le joueur 1 utilise la première manette ; le joueur 2 utilise la deuxième manette ou, si choisi ici, le clavier. Avec « Joueur 1 », le clavier et la première manette contrôlent tous deux le joueur 1."),
"Player 1": ("1P", "Joueur 1"),
"Player 2": ("2P", "Joueur 2"),
"HD textures": ("HDテクスチャ", "Textures HD"),
"Experimental. Texture pack from game\\mods (for example upscaled textures); it may crash the game. Off shows the original textures.":
 ("実験的機能。game\\mods のテクスチャパック（高解像度化したテクスチャなど）。ゲームがクラッシュすることがあります。オフでは元のテクスチャを表示します。",
  "Expérimental. Pack de textures de game\\mods (par exemple des textures agrandies) ; il peut faire planter le jeu. Désactivé affiche les textures d'origine."),
"Internal resolution": ("内部解像度", "Résolution interne"),
"Renders the game at a higher resolution, then fits it to your screen. On a 1080p screen, 2x looks sharper than native 1080p. 3x is for 4K screens and strong GPUs.":
 ("ゲームを高い解像度で描画し、画面に合わせて縮小します。1080p の画面では 2x の方がネイティブ 1080p よりくっきり見えます。3x は 4K 画面と高性能GPU向けです。",
  "Affiche le jeu dans une résolution plus élevée, puis l'adapte à votre écran. Sur un écran 1080p, 2x est plus net que le 1080p natif. 3x est pour les écrans 4K et les cartes graphiques puissantes."),
"Anti-aliasing": ("アンチエイリアス", "Anticrénelage"),
"Smooths jagged edges (FXAA). For the smoothest image, also raise the internal resolution: 2x or 3x is supersampling, the strongest anti-aliasing.":
 ("ギザギザの輪郭をなめらかにします（FXAA）。最もなめらかにするには内部解像度も上げてください。2x や 3x はスーパーサンプリングで、最も強力なアンチエイリアスです。",
  "Lisse les bords crénelés (FXAA). Pour l'image la plus lisse, augmentez aussi la résolution interne : 2x ou 3x, c'est du suréchantillonnage, l'anticrénelage le plus fort."),
"FXAA (strong)": ("FXAA（強）", "FXAA (fort)"),
"Texture filtering": ("テクスチャフィルタリング", "Filtrage des textures"),
"Makes textures sharper at oblique angles (anisotropic filtering).":
 ("斜めから見たテクスチャをくっきりさせます（異方性フィルタリング）。",
  "Rend les textures plus nettes vues de biais (filtrage anisotrope)."),
"Game default": ("ゲームの標準", "Par défaut du jeu"),
"Low-latency mode": ("低遅延モード", "Mode faible latence"),
"Turns V-Sync off so controls respond faster; the game still runs at 60 FPS. Slight screen tearing may appear.":
 ("垂直同期をオフにして操作の反応を速くします。ゲームは 60 FPS のまま動きます。画面にわずかなティアリングが出ることがあります。",
  "Désactive la synchro verticale pour des commandes plus réactives ; le jeu reste à 60 FPS. Un léger déchirement de l'image peut apparaître."),
"Game speed lock": ("ゲーム速度ロック", "Verrou de vitesse du jeu"),
"Keeps the game at 60 FPS, its original speed. Auto turns it on by itself when V-Sync is off or the game runs too fast (screens above 60 Hz). Choose Always if the game still runs too fast.":
 ("ゲームを本来の速度である 60 FPS に保ちます。自動では、垂直同期がオフのときやゲームが速すぎるとき（60 Hz を超える画面）に自動でオンになります。それでも速すぎる場合は「常に」を選んでください。",
  "Garde le jeu à 60 FPS, sa vitesse d'origine. Auto l'active tout seul quand la synchro verticale est désactivée ou que le jeu va trop vite (écrans au-dessus de 60 Hz). Choisissez Toujours si le jeu va encore trop vite."),
"Auto (recommended)": ("自動（推奨）", "Auto (recommandé)"),
"Always": ("常に", "Toujours"),
"Show FPS": ("FPS を表示", "Afficher les FPS"),
"Shows in a corner how many frames per second the game draws. At its normal speed it is 60.":
 ("ゲームが 1 秒間に描画するフレーム数を隅に表示します。通常の速度では 60 です。",
  "Affiche dans un coin le nombre d'images par seconde du jeu. À sa vitesse normale, c'est 60."),
"Off (V-Sync)": ("オフ（垂直同期）", "Désactivé (synchro V)"),
"On": ("オン", "Activé"),
"Fullscreen": ("フルスクリーン", "Plein écran"),
"Play in fullscreen or in a window.": ("フルスクリーンかウィンドウでプレイします。", "Jouer en plein écran ou en fenêtre."),
"Off (windowed)": ("オフ（ウィンドウ）", "Désactivé (fenêtre)"),
"Options": ("オプション", "Options"),
"Save and close": ("保存して閉じる", "Enregistrer et fermer"),
"Save and restart the game": ("保存してゲームを再起動", "Enregistrer et redémarrer le jeu"),
"Extract textures (for mods)": ("テクスチャを抽出（MOD用）", "Extraire les textures (pour les mods)"),
"Close": ("閉じる", "Fermer"),
"PLAY": ("プレイ", "JOUER"),
"Exit": ("終了", "Quitter"),
"* This change takes effect after restarting the game.": ("※ この変更はゲームの再起動後に反映されます。", "* Ce changement prend effet après le redémarrage du jeu."),
"Extracting textures to texture_dump...": ("texture_dump にテクスチャを抽出中…", "Extraction des textures vers texture_dump…"),
"Textures extracted to the texture_dump folder:": ("texture_dump フォルダに抽出したテクスチャ：", "Textures extraites dans le dossier texture_dump :"),
"failed": ("失敗", "échecs"),
"Saves every game texture as PNG (original names) to texture_dump. Upscale or edit any of them (Gigapixel etc.) and put the result in game\\Data with the same folder and name; PNG or JPG work, and names with an upscaler suffix are fine. The game converts it by itself.":
 ("ゲームのすべてのテクスチャを PNG（元の名前）で texture_dump に保存します。好きなものを高解像度化・編集し（Gigapixel など）、同じフォルダと名前で game\\Data に置いてください。PNG でも JPG でもよく、アップスケーラーの接尾辞が付いた名前でも構いません。ゲームが自動で変換します。",
  "Enregistre toutes les textures du jeu en PNG (noms d'origine) dans texture_dump. Agrandissez ou modifiez celles que vous voulez (Gigapixel, etc.) et placez le résultat dans game\\Data avec le même dossier et le même nom ; le PNG et le JPG fonctionnent, et les noms avec un suffixe d'upscaler aussi. Le jeu les convertit tout seul."),
"Keyboard keys": ("キーボードのキー", "Touches du clavier"),
"Move: W A S D            Menus: Shift + arrows\nA (shoot/confirm): Space    B (back): Backspace\nX: L    Y: P    LB: 1    RB: 3    Start: Enter    Back: Tab\nAdvanced key settings: F4 (ReXGlue settings)":
 ("移動：W A S D            メニュー：Shift + 矢印キー\nA（ショット/決定）：Space    B（戻る）：Backspace\nX：L    Y：P    LB：1    RB：3    Start：Enter    Back：Tab\nキーの詳細設定：F4（ReXGlue の設定）",
  "Déplacement : W A S D            Menus : Maj + flèches\nA (tirer/valider) : Espace    B (retour) : Retour arrière\nX : L    Y : P    LB : 1    RB : 3    Start : Entrée    Back : Tab\nRéglage avancé des touches : F4 (réglages ReXGlue)"),
"Controller: D-pad changes, A selects.  Keyboard: arrows, Enter.  Mouse: click.":
 ("コントローラー：十字キーで変更、A で決定。  キーボード：矢印キー、Enter。  マウス：クリック。",
  "Manette : la croix change, A valide.  Clavier : flèches, Entrée.  Souris : clic."),
"Controller: D-pad changes, A selects, B closes.  Keyboard: arrows, Enter, Esc.":
 ("コントローラー：十字キーで変更、A で決定、B で閉じる。  キーボード：矢印キー、Enter、Esc。",
  "Manette : la croix change, A valide, B ferme.  Clavier : flèches, Entrée, Échap."),
"Open/close this menu: F1 or L3 + R3": ("このメニューの開閉：F1 または L3 + R3", "Ouvrir/fermer ce menu : F1 ou L3 + R3"),
"This option cannot be changed right now.": ("この設定は今は変更できません。", "Cette option ne peut pas être modifiée pour le moment."),
"Settings saved.": ("設定を保存しました。", "Réglages enregistrés."),
"Could not save the settings.": ("設定を保存できませんでした。", "Impossible d'enregistrer les réglages."),
"Cleared all characters!": ("全キャラクリア！", "Tous les personnages terminés !"),
"Clear the game with every character in ARRANGE 360 MODE single play or story mode. Continues allowed.":
 ("ARRANGE 360 MODE のシングルプレイかストーリーモードで、全キャラクターでクリアする。コンティニュー可。",
  "Terminez le jeu avec chaque personnage en ARRANGE 360 MODE, en solo ou en mode histoire. Continues autorisés."),
"Cleared no continues!": ("ノーコンティニュークリア！", "Terminé sans continue !"),
"Clear ARRANGE 360 MODE single play or story mode without continues, with any character.":
 ("ARRANGE 360 MODE のシングルプレイかストーリーモードを、どのキャラクターでもいいのでノーコンティニューでクリアする。",
  "Terminez l'ARRANGE 360 MODE, en solo ou en mode histoire, sans continue, avec n'importe quel personnage."),
"It's so mind blowing!": ("マインドブローイング！", "C'est époustouflant !"),
"Clear MIND BLOWING difficulty in ARRANGE 360 MODE single play or story mode. Continues allowed.":
 ("ARRANGE 360 MODE のシングルプレイかストーリーモードで、難易度 MIND BLOWING をクリアする。コンティニュー可。",
  "Terminez la difficulté MIND BLOWING en ARRANGE 360 MODE, en solo ou en mode histoire. Continues autorisés."),
"Oh, cherry blossoms!": ("ああ、桜！", "Oh, les fleurs de cerisier !"),
"Clear the game with Sakurako in ARRANGE 360 MODE single play or story mode. Continues allowed.":
 ("ARRANGE 360 MODE のシングルプレイかストーリーモードで、サクラコでクリアする。コンティニュー可。",
  "Terminez le jeu avec Sakurako en ARRANGE 360 MODE, en solo ou en mode histoire. Continues autorisés."),
"You're really into it, eh?": ("やり込んでるね？", "Tu y as pris goût, hein ?"),
"Clear NO PROBLEM, HEART POUNDING and HIGH ANXIETY in ARRANGE 360 MODE single play. Continues allowed.":
 ("ARRANGE 360 MODE のシングルプレイで NO PROBLEM、HEART POUNDING、HIGH ANXIETY をクリアする。コンティニュー可。",
  "Terminez NO PROBLEM, HEART POUNDING et HIGH ANXIETY en ARRANGE 360 MODE solo. Continues autorisés."),
"Star Coins MAX to the MAX power!": ("スターコイン、マックスパワー！", "Pièces étoile au MAXIMUM !"),
"Max out the Star Coins in ARRANGE 360 MODE single play, and in Score attack and Boss attack of CHALLENGE MODE.":
 ("ARRANGE 360 MODE のシングルプレイと、CHALLENGE MODE のスコアアタック・ボスアタックで、スターコインを最大にする。",
  "Atteignez le maximum de pièces étoile en ARRANGE 360 MODE solo, ainsi qu'en Score attack et Boss attack du CHALLENGE MODE."),
"You're a card master, too!": ("カードマスターでもある！", "Tu es aussi maître des cartes !"),
"Use every kind of magic card (ARRANGE 360 MODE single play and story mode add up).":
 ("すべての種類の魔法カードを使う（ARRANGE 360 MODE のシングルプレイとストーリーモードは合算）。",
  "Utilisez chaque type de carte magique (le solo et le mode histoire de l'ARRANGE 360 MODE s'additionnent)."),
"Hearts are a good thing!": ("ハートはいいもの！", "Les cœurs, c'est bien !"),
"Buy ten 1UP hearts (ARRANGE 360 MODE single play and story mode add up).":
 ("1UP ハートを10個買う（ARRANGE 360 MODE のシングルプレイとストーリーモードは合算）。",
  "Achetez dix cœurs 1UP (le solo et le mode histoire de l'ARRANGE 360 MODE s'additionnent)."),
"Don't go touch crazy!": ("おさわり禁止！", "Pas touche !"),
"Get kicked out of the shop 13 times (ARRANGE 360 MODE single play and story mode add up).":
 ("ショップから13回追い出される（ARRANGE 360 MODE のシングルプレイとストーリーモードは合算）。",
  "Faites-vous expulser de la boutique 13 fois (le solo et le mode histoire de l'ARRANGE 360 MODE s'additionnent)."),
"A challenger!": ("挑戦者！", "Un challenger !"),
"Play Score attack and Boss attack in CHALLENGE MODE.": ("CHALLENGE MODE のスコアアタックとボスアタックを遊ぶ。", "Jouez au Score attack et au Boss attack du CHALLENGE MODE."),
"Master alchemist!": ("錬金術の達人！", "Maître alchimiste !"),
"Turn enemy bullets into a total of 1,000,000 G (ARRANGE MODE single play and story mode add up).":
 ("敵弾を合計 1,000,000 G に変える（ARRANGE MODE のシングルプレイとストーリーモードは合算）。",
  "Transformez des tirs ennemis en 1 000 000 G au total (le solo et le mode histoire de l'ARRANGE MODE s'additionnent)."),
"How far will you make it?!": ("どこまで行ける？！", "Jusqu'où iras-tu ?!"),
"Beat the 20th round's Draupnir in Boss attack of CHALLENGE MODE.": ("CHALLENGE MODE のボスアタックで、20ラウンド目のドラウプニルを倒す。", "Battez le Draupnir de la 20e manche en Boss attack du CHALLENGE MODE."),
"Achievements": ("実績", "Succès"),
"Unlocked:": ("解除済み：", "Débloqués :"),
"B / Esc: close": ("B / Esc：閉じる", "B / Échap : fermer"),
"Unlock everything (experimental)": ("すべて解放（実験的）", "Tout débloquer (expérimental)"),
"Experimental. Opens the two secret witches and the secret difficulty in both modes, without playing for them. Your save is not changed: Off locks them again.":
 ("実験的機能。隠しキャラクターの魔女2人と、両モードの隠し難易度を、プレイせずに解放します。セーブデータは変更されません。オフにすると元に戻ります。",
  "Expérimental. Débloque les deux sorcières secrètes et la difficulté secrète dans les deux modes, sans avoir à les gagner. Votre sauvegarde n'est pas modifiée : Désactivé les verrouille à nouveau."),
"Cheat: invincible (experimental)": ("チート：無敵（実験的）", "Triche : invincible (expérimental)"),
"Experimental. Your witch takes no damage. Uses the game's own developer switch.":
 ("実験的機能。魔女がダメージを受けなくなります。ゲームに残っている開発者用の設定を使います。",
  "Expérimental. Votre sorcière ne subit aucun dégât. Utilise l'option de développeur du jeu lui-même."),
"Cheat: infinite lives (experimental)": ("チート：残機無限（実験的）", "Triche : vies infinies (expérimental)"),
"Experimental. A heart you lose comes right back, so the game never ends.":
 ("実験的機能。失ったハートはすぐに戻るので、ゲームオーバーになりません。",
  "Expérimental. Un cœur perdu revient aussitôt : la partie ne se termine jamais."),
"Cheat: money (experimental)": ("チート：お金（実験的）", "Triche : argent (expérimental)"),
"Experimental. Multiplies the gold you pick up, or keeps it always full (999999).":
 ("実験的機能。拾ったゴールドを倍増するか、常に最大（999999）にします。",
  "Expérimental. Multiplie l'or ramassé, ou le garde toujours au maximum (999999)."),
"Infinite": ("無限", "Infini"),
"Cheat: score (experimental)": ("チート：スコア（実験的）", "Triche : score (expérimental)"),
"Experimental. Multiplies the points you earn.": ("実験的機能。獲得するスコアを倍増します。", "Expérimental. Multiplie les points gagnés."),
"Cheat: damage (experimental)": ("チート：ダメージ（実験的）", "Triche : dégâts (expérimental)"),
"Experimental. Multiplies the damage of your shots, magic and bombs, or makes every hit destroy the enemy.":
 ("実験的機能。ショット・魔法・ボムのダメージを倍増するか、一撃で敵を倒せるようにします。",
  "Expérimental. Multiplie les dégâts de vos tirs, magies et bombes, ou fait détruire l'ennemi à chaque coup."),
"One hit": ("一撃", "Un coup"),
"Cheat: infinite magic (experimental)": ("チート：魔力無限（実験的）", "Triche : magie infinie (expérimental)"),
"Experimental. The magic gauge (the barrier that slows the bullets) never runs out.":
 ("実験的機能。魔力ゲージ（弾を遅くするバリア）が減らなくなります。",
  "Expérimental. La jauge de magie (la barrière qui ralentit les tirs) ne s'épuise jamais."),
"Press Y / R again to reset all achievements. B / Esc: cancel":
 ("もう一度 Y / R を押すと実績がすべてリセットされます。B / Esc：キャンセル",
  "Appuyez encore sur Y / R pour réinitialiser tous les succès. B / Échap : annuler"),
"B / Esc: close    Y / R: reset achievements":
 ("B / Esc：閉じる    Y / R：実績をリセット", "B / Échap : fermer    Y / R : réinitialiser les succès"),
"Cheats (experimental) >": ("チート（実験的） >", "Triches (expérimental) >"),
"Cheats (experimental)": ("チート（実験的）", "Triches (expérimental)"),
"< Back": ("< 戻る", "< Retour"),
"Unlock everything, invincibility, infinite lives, money and score.":
 ("すべて解放、無敵、残機無限、お金、スコア。", "Tout débloquer, invincibilité, vies infinies, argent et score."),
}
import json,sys
def c(x): return json.dumps(x,ensure_ascii=False)
out=['// Japanese and French text of the menu, keyed by its English text (generated by',
     '// tlscripts/menu_lang.py). Text that is not here stays in English.',
     '#include <cstring>','#include <string_view>','#include <unordered_map>','',
     'namespace {','struct JaFr { const char* ja; const char* fr; };',
     'const std::unordered_map<std::string_view, JaFr>& Table() {',
     '  static const std::unordered_map<std::string_view, JaFr> table = {']
for k,(ja,fr) in T.items(): out.append(f'      {{{c(k)}, {{{c(ja)}, {c(fr)}}}}},')
out+=['  };','  return table;','}','}  // namespace','',
      'const char* TranslateMenuText(const char* en, int lang) {',
      '  if (!en) return en;','  auto it = Table().find(en);','  if (it == Table().end()) return en;',
      '  return lang == 2 ? it->second.ja : it->second.fr;','}','']
open(sys.argv[1],'w').write('\n'.join(out))
