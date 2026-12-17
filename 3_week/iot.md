# IOT

## Popis systemu
System pre zber a spracovanie dat. Pozostava z:
* Centralna jednotka - spravca zoznamu zariadeni
* Svietidlo - zariadenie na osvetlenie
* Termostat - zariadenie na regulaciu teploty
* Alarm - bezpecnostne zariadenie

## Architektura

![Architektura](architektura.png)

## Kod
```C++
class CentralUnit {
private:
    std::vector<Device*> m_devices;
};

class IDiagnostic {
public:
    virtual void runDiagnostic() = 0;
}

class Device implements IDiagnostic {
public: override void runDiagnostic();
private:
    std::string name_;
    std::string type_;
    uint_16t id_;
}

class TemperatureSensor : public Device {
public:
    float getTemperature() const;
    void sendTemperature();
}

class Termostat : public Device {
private:
    TemperatureSensor temperatureSensor_;
}

class Light : public Device {}

class Alarm : public Device {}
```
