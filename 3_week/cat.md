# Úvod
Na označenie nadpisov používame znak `#`. `n` mriežok označuje nadpis `n`tej
úrovne.
Na oddelenie odstavcov používame prázdny riadok. Pre naformátovanie slov
v odstavci neproporciálnym písmom používame znaky ``. Slová môžeme zvýrazniť
*kurzívou* alebo ešte viac zvýrazniť **tučným písmom**.

Do dokumentu môžeme vkladať obrázky touto syntaxou:
![UML class diagram](cat.png)

Do `[]` sa píše alternatívny popis obrázku (ak sa ho nepodarí načítať).
## Zoznamy
Vytváranie zoznamov je veľmi jednoduché:
- Cat
- Mouse
## Kód
Vloženie ukážky zdrojového kódu je tiež veľmi jednoduché:
```C++
class Cat {
public:
int getLives() const;
private:
std::string m_name;
};
```