# Themes — вигляд меню iDrive

English: [README.md](README.md)

Інший вигляд iDrive просто з екрана блока: весь фон головного екрана, картки із заголовками й рамками, значки, маркер
фокуса й кольори меню. Стоковий вигляд повертається однією дією.

![Sakura і Merry Christmas на головному екрані емулятора](home.png)

![Список тем і перегляд, ще до будь-яких змін](screen.png)

## Теми

<table>
<tr>
<td width="50%"><img src="looks/aurora/screen.png" alt="Aurora" width="100%"><br>
<b>Aurora</b>: зелено-фіолетове північне сяйво</td>
<td width="50%"><img src="looks/carbon/screen.png" alt="Carbon" width="100%"><br>
<b>Carbon</b>: темне плетіння з червоним акцентом</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/amber/screen.png" alt="Contour amber" width="100%"><br>
<b>Contour amber</b>: тонкі лінії мапи, їх малює скрипт</td>
<td width="50%"><img src="looks/contour/ice/screen.png" alt="Contour ice" width="100%"><br>
<b>Contour ice</b>: ті самі лінії, крижаний блакитний</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/lime/screen.png" alt="Contour lime" width="100%"><br>
<b>Contour lime</b>: ті самі лінії, лаймовий</td>
<td width="50%"><img src="looks/hifi/screen.png" alt="Hi-Fi" width="100%"><br>
<b>Hi-Fi</b>: динаміки, латунь і золоті звукові хвилі</td>
</tr>
<tr>
<td width="50%"><img src="looks/jdm/screen.png" alt="JDM Night" width="100%"><br>
<b>JDM Night</b>: пурпурні й блакитні вогні нічної швидкісної траси</td>
<td width="50%"><img src="looks/mstripes/screen.png" alt="M Stripes" width="100%"><br>
<b>M Stripes</b>: три гоночні смуги на карбоні й титані</td>
</tr>
<tr>
<td width="50%"><img src="looks/christmas/screen.png" alt="Merry Christmas" width="100%"><br>
<b>Merry Christmas</b>: засніжене село, подарунки й гірлянда</td>
<td width="50%"><img src="looks/racing/screen.png" alt="Racing" width="100%"><br>
<b>Racing</b>: червоні сліди фар під вогнями піт-лейну</td>
</tr>
<tr>
<td width="50%"><img src="looks/sakura/screen.png" alt="Sakura" width="100%"><br>
<b>Sakura</b>: вишневий цвіт у місячному сяйві на темно-сливовому тлі</td>
<td width="50%"><img src="looks/sunset/screen.png" alt="Sunset" width="100%"><br>
<b>Sunset</b>: пурпур і помаранч у стилі вісімдесятих</td>
</tr>
<tr>
<td width="50%"><img src="looks/potuzhna/screen.png" alt="Потужна" width="100%"><br>
<b>Потужна</b>: прапор над нічним пшеничним полем, державний герб, вишивка, гетьманська булава</td>
<td width="50%"><img src="looks/thanksai/screen.png" alt="thanksAi" width="100%"><br>
<b>thanksAi</b>: срібло кузова під студійною лампою, графітові картки без рамок, бірюзовий маркер</td>
</tr>
<tr>
<td width="50%"><img src="looks/eifelring/screen.png" alt="Eifel Ring" width="100%"><br>
<b>Eifel Ring</b>: лісова гоночна траса в сутінках і справжнє коло Нордшляйфе</td>
<td width="50%"><img src="looks/coderain/screen.png" alt="Code Rain" width="100%"><br>
<b>Code Rain</b>: стовпці вигаданих знаків, що падають на чорному</td>
</tr>
<tr>
<td width="50%"><img src="looks/shalom/screen.png" alt="Shalom" width="100%"><br>
<b>Shalom</b>: золоте світло над старим кам'яним містом, оливкові гілки, зірка Давида</td>
<td width="50%"><img src="looks/offroad/screen.png" alt="Offroad" width="100%"><br>
<b>Offroad</b>: гори на заході сонця, позашляховик зі світлом на даху, сліди в багнюці</td>
</tr>
<tr>
<td width="50%"><img src="looks/gold/screen.png" alt="Gold" width="100%"><br>
<b>Gold</b>: стоси перев’язаних пачок, купа розсипаних купюр, золоті злитки й банкноти, що летять у повітрі</td>
<td width="50%"><img src="looks/shalomgold/screen.png" alt="Shalom Gold" width="100%"><br>
<b>Shalom Gold</b>: золотий Єрусалим, золоті зірки Давида й семисвічник</td>
</tr>
</table>

Обрис кола в Eifel Ring: картографічні дані © учасники [OpenStreetMap](https://www.openstreetmap.org/copyright),
ліцензія Open Database License.

Це знімки екрана емулятора з усіма шістьма картками домашнього екрана. Маленькі значки біля назв — рідні значки блока:
тема задає лише їхній колір, а застосунок фарбує файли твого блока, коли ставить тему. Джерела решти лежать у `looks/`,
стрілки й розділювачі малює `tools/draw_shapes.py`. Формат теми і як зробити свою:
[themes.uk.md](https://github.com/nbte-online/nbte-sdk/blob/main/docs/themes.uk.md); починати зручно з Contour. Deck,
Engine Monitor і Telegram теж беруть акцентний колір теми.

Свої теми клади в `/var/opt/themes/packages/` у плоскому вигляді:

```bash
cd sdk && python3 -m nbte.theme flat MY_THEME_FOLDER --out OUT    # файли з OUT скопіюй у ту теку
```

Тема звідти має перевагу над темою із застосунку з такою самою назвою.

## Стан (2026-12-25)

- Тести на комп'ютері перевіряють встановлення, наступну тему, повернення до стоку, оновлення прошивки, невдалий запис
  і пошкоджену стокову копію.
- В емуляторі: застосовано кожну тему, одну тему поверх іншої, і повернуто стоковий вигляд, де всі файли збіглися з
  прошивкою.
- Також в емуляторі: рядок у ConnectedDrive (є лише без Apps) і кнопка **Restart iDrive now**.
- Гірлянди Merry Christmas блимають в емуляторі; застосунок п'ять разів перезавантажили просто під час блимання.
- На авто ще не пробували: кольорове небо, оформлені картки, гірлянди й кнопку перезапуску бачили лише в емуляторі.

## Як це працює

1. Відкрий Themes: застосунок стоїть у списку **Apps**, а якщо Apps не встановлено — у меню ConnectedDrive. Крути
   контролер: картинка поруч зі списком показує вигляд, на якому стоїть курсор. Натисни, щоб відкрити його. Нічого не
   зміниться, поки не натиснеш **Use this look**.
2. Натисни **Restart iDrive now** або тримай ручку гучності близько 30 секунд. Меню читають вигляд лише під час запуску.
3. **Stock look** у тому ж списку повертає всі файли. Зроби це **до** видалення застосунку: після видалення повернути
   їх буде нікому.

Перед першою зміною програма `themes-qnx` зберігає копію кожного стокового файлу. Новий файл вона пише поруч зі старим,
перечитує, перейменовує й перевіряє ще раз. Якщо запис не вдався, повертає стокові файли. Кожна тема починає зі стокових
файлів, тому дві теми не змішуються. Системний розділ відкритий на запис лише на час самого запису.
Кольоровому небу потрібні ще два шейдери: програма копіює їх з іншої теки того самого блока, тож у пакеті немає
жодного файлу BMW. Фон під горизонтом лежить на пласкій формі, яку теж зробили ми.

**Merry Christmas** вміє блимати: відкрий її, коли вона вже стоїть, і натисни **Blinking lights**. Перемикач діє одразу,
спершу він вимкнений. Гірлянди блимають і під час руху, тож не вмикай їх, якщо вони відволікають. Застосунок міняє
картинки лише в пам'яті меню, файлів для цього не пише.

Якщо тему ставили з комп'ютера через `asset-tool theme`, спершу зроби там `restore`: інакше її файли збережуться як
стокові.

## Налаштування власника

Усе лежить у `/var/opt/themes/` і переживає оновлення застосунку: `stock/` тримає стокові копії, `current.txt` називає
поточну тему, `blink.txt` містить `on`, коли гірлянди блимають, `last.log` розповідає, що зробив останній запуск.

## Збірка й тести

```bash
./build.sh                          # packages/Themes
python3 tests/test_themes.py        # тести на комп'ютері
```

На блоці програму можна запустити й руками: `themes-qnx list | apply ID VARIANT | restore | restart`, із `--dry-run` вона лише
покаже план.

## Подяки

Чужого коду немає. Картинки Contour, Потужної, thanksAi, Eifel Ring, Code Rain,
Shalom, Shalom Gold, Offroad і Gold малюють наші скрипти; великі картинки решти тем згенеровано для цього проєкту
моделлю зображень. Герб у Потужній: малий герб України (проєкт Василя Кричевського, малюнок Alex Khristov,
Wikimedia Commons, суспільне надбання); булава: наша власна 3D-модель за фотографією булави Богдана Хмельницького.

## Контакт

Питання, ідеї, помилки: info@nbte.online. Встановити застосунки в авто: [nbte.online](https://nbte.online).
