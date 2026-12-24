# Themes — вигляд меню iDrive

English: [README.md](README.md)

Інший вигляд iDrive просто з екрана блока: весь фон головного екрана, картки із заголовками й рамками, значки, маркер
фокуса й кольори меню. Стоковий вигляд повертається однією дією.

![Sakura і Merry Christmas на головному екрані емулятора](home.png)

![Список тем і перегляд, ще до будь-яких змін](screen.png)

## Теми

<table>
<tr>
<td width="50%"><img src="looks/aurora/preview.png" alt="Aurora" width="100%"><br>
<b>Aurora</b>: зелено-фіолетове північне сяйво</td>
<td width="50%"><img src="looks/carbon/preview.png" alt="Carbon" width="100%"><br>
<b>Carbon</b>: темне плетіння з червоним акцентом</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/amber/preview.png" alt="Contour amber" width="100%"><br>
<b>Contour amber</b>: тонкі лінії мапи, їх малює скрипт</td>
<td width="50%"><img src="looks/contour/ice/preview.png" alt="Contour ice" width="100%"><br>
<b>Contour ice</b>: ті самі лінії, крижаний блакитний</td>
</tr>
<tr>
<td width="50%"><img src="looks/contour/lime/preview.png" alt="Contour lime" width="100%"><br>
<b>Contour lime</b>: ті самі лінії, лаймовий</td>
<td width="50%"><img src="looks/hifi/preview.png" alt="Hi-Fi" width="100%"><br>
<b>Hi-Fi</b>: динаміки, латунь і золоті звукові хвилі</td>
</tr>
<tr>
<td width="50%"><img src="looks/jdm/preview.png" alt="JDM Night" width="100%"><br>
<b>JDM Night</b>: пурпурні й блакитні вогні нічної швидкісної траси</td>
<td width="50%"><img src="looks/mstripes/preview.png" alt="M Stripes" width="100%"><br>
<b>M Stripes</b>: три гоночні смуги на карбоні й титані</td>
</tr>
<tr>
<td width="50%"><img src="looks/christmas/preview.png" alt="Merry Christmas" width="100%"><br>
<b>Merry Christmas</b>: засніжене село, подарунки й гірлянда</td>
<td width="50%"><img src="looks/racing/preview.png" alt="Racing" width="100%"><br>
<b>Racing</b>: червоні сліди фар під вогнями піт-лейну</td>
</tr>
<tr>
<td width="50%"><img src="looks/sakura/preview.png" alt="Sakura" width="100%"><br>
<b>Sakura</b>: вишневий цвіт у місячному сяйві на темно-сливовому тлі</td>
<td width="50%"><img src="looks/sunset/preview.png" alt="Sunset" width="100%"><br>
<b>Sunset</b>: пурпур і помаранч у стилі вісімдесятих</td>
</tr>
<tr>
<td width="50%"><img src="looks/potuzhna/preview.png" alt="Потужна" width="100%"><br>
<b>Потужна</b>: прапор над нічним пшеничним полем, тризуб, вишивка, золота булава</td>
</tr>
</table>

Це знімки екрана емулятора. Джерела лежать у `looks/`, значки фарбує `tools/draw_icons.py`. Формат теми і як
зробити свою: [themes.uk.md](https://github.com/nbte-online/nbte-sdk/blob/main/docs/themes.uk.md); починати зручно з
Contour. Deck, Engine Monitor і Telegram теж беруть акцентний колір теми.

Свої теми клади в `/var/opt/themes/packages/` у плоскому вигляді:

```bash
cd sdk && python3 -m nbte.theme flat MY_THEME_FOLDER --out OUT    # файли з OUT скопіюй у ту теку
```

Тема звідти має перевагу над темою із застосунку з такою самою назвою.

## Стан (2026-12-24)

- Тести на комп'ютері перевіряють встановлення, наступну тему, повернення до стоку, оновлення прошивки, невдалий запис
  і пошкоджену стокову копію.
- В емуляторі: застосовано кожну тему, одну тему поверх іншої, і повернуто стоковий вигляд, де всі файли збіглися з
  прошивкою.
- На авто ще не пробували: кольорове небо й оформлені картки бачили лише в емуляторі.

## Як це працює

1. Відкрий Themes і крути контролер: картинка поруч зі списком показує вигляд, на якому стоїть курсор. Натисни, щоб
   відкрити його. Нічого не зміниться, поки не натиснеш **Use this look**.
2. Перезапусти блок: тримай ручку гучності близько 30 секунд. Меню читають кольори лише під час запуску.
3. **Stock look** у тому ж списку повертає всі файли. Зроби це **до** видалення застосунку: після видалення повернути
   їх буде нікому.

Перед першою зміною програма `themes-qnx` зберігає копію кожного стокового файлу. Новий файл вона пише поруч зі старим,
перечитує, перейменовує й перевіряє ще раз. Якщо запис не вдався, повертає стокові файли. Кожна тема починає зі стокових
файлів, тому дві теми не змішуються. Системний розділ відкритий на запис лише на час самого запису.
Кольоровому небу потрібні ще два шейдери: програма копіює їх з іншої теки того самого блока, тож у пакеті немає
жодного файлу BMW. Фон під горизонтом лежить на пласкій формі, яку теж зробили ми.

Якщо тему ставили з комп'ютера через `asset-tool theme`, спершу зроби там `restore`: інакше її файли збережуться як
стокові.

## Налаштування власника

Усе лежить у `/var/opt/themes/` і переживає оновлення застосунку: `stock/` тримає стокові копії, `current.txt` називає
поточну тему, `last.log` розповідає, що зробив останній запуск.

## Збірка й тести

```bash
./build.sh                          # packages/Themes
python3 tests/test_themes.py        # тести на комп'ютері
```

На блоці програму можна запустити й руками: `themes-qnx list | apply ID VARIANT | restore`, із `--dry-run` вона лише
покаже план.

## Подяки

Чужого коду й картинок немає. Картинки Contour малює наш скрипт; великі картинки решти тем
згенеровано для цього проєкту моделлю зображень.

## Контакт

Питання, ідеї, помилки: info@nbte.online. Встановити застосунки в авто: [nbte.online](https://nbte.online).
