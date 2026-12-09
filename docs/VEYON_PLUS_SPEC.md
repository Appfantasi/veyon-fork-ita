# veyon_plus — specifica tecnica iniziale

## Obiettivo

Realizzare una derivazione autonoma denominata **veyon_plus**, basata sul fork `Appfantasi/veyon-fork-ita`, per un laboratorio Windows 11 composto da una postazione docente e 28 postazioni studenti. La rete operativa è la LAN locale: le funzioni didattiche non devono dipendere da servizi cloud o da una connessione Internet.

Lo sviluppo avviene sul branch `veyon_plus-development`. Il branch `main` non viene modificato.

## Requisiti approvati

### Monitoraggio schermi
- Intervallo di aggiornamento predefinito: **5 secondi**.
- Comando globale per sospendere la cattura degli schermi di tutti i PC studenti.
- Comando per riprendere la cattura su tutti i PC.
- Ripresa selettiva: il docente può scegliere un sottoinsieme dei PC da riattivare.
- Possibilità di escludere singoli PC dalla cattura e di modificare la selezione durante la lezione.
- La sospensione deve interrompere effettivamente gli aggiornamenti framebuffer, non limitarsi a nascondere le anteprime nell'interfaccia.
- Le funzioni di controllo remoto e i messaggi didattici devono continuare a funzionare quando la cattura è sospesa.

### Chat
- Chat bidirezionale docente-studente.
- Identificazione del PC studente mittente.
- Messaggi e risposte associati alla postazione corretta, senza confondere le risposte di studenti diversi.

### Quiz Advanced
- Scelta multipla.
- Risposta aperta.
- Vero/falso.
- Invio ai PC selezionati o a tutta la classe.
- Raccolta delle risposte e visualizzazione dei risultati per studente e riepilogo della classe.
- Chiusura del quiz e possibilità di mostrare/correggere i risultati dal docente.

### Distribuzione
- Installer docente separato.
- Installer agente studente separato.
- Possibilità di installare manualmente il solo agente su un singolo PC studente.
- Installazione e funzionamento nella LAN locale.

## Note tecniche emerse dall'ispezione iniziale

- Il progetto usa CMake e Qt 6 come configurazione predefinita; la compilazione Windows è già prevista dal workflow GitHub Actions tramite MinGW per x86 e x64.
- Il repository contiene già i plugin `chat` e `quickquiz`.
- Il plugin `quickquiz` attuale invia la domanda tramite il sistema FeatureMessage di Veyon, ma restituisce le risposte tramite datagrammi UDP broadcast sulla porta 11412. Il formato attuale supporta solo le opzioni A-D.
- Il plugin `chat` attuale usa FeatureMessage per aprire la chat e inviare messaggi dal docente allo studente, ma usa UDP broadcast sulla porta 11411 per le risposte degli studenti e per la notifica di mano alzata.
- Il livello di controllo dei PC espone `ComputerControlInterface::UpdateMode` con modalità Disabled, Basic, Monitoring, Live e FeatureControlOnly. Il livello VNC espone `setFramebufferUpdateInterval()` e `setSkipFramebufferUpdates()`.
- Questi elementi consentono di progettare il controllo della cattura senza confonderlo con la semplice visibilità delle miniature. Prima dell'implementazione va verificato il ciclo di aggiornamento completo e il comportamento delle modalità esistenti, per non interrompere controllo remoto, connessioni e funzionalità Veyon standard.

## Piano di implementazione

1. Completare la mappatura dei punti di ingresso del monitoraggio, delle miniature e della gestione delle connessioni.
2. Implementare la gestione centralizzata dello stato di cattura per PC, con sospensione globale, esclusione individuale, ripresa totale e ripresa selettiva.
3. Collegare l'intervallo predefinito di 5 secondi al meccanismo effettivo di aggiornamento framebuffer e aggiungere la regolazione da interfaccia.
4. Estendere il quiz con i tre tipi di domanda, protocollo di invio/risposta e risultati per studente.
5. Rendere affidabile la chat bidirezionale e identificare il mittente attraverso il canale di comunicazione del progetto, evitando risposte UDP broadcast non correlate a una sessione.
6. Preparare workflow e installer Windows separati per docente e agente studente, mantenendo un pacchetto agente installabile autonomamente.
7. Compilare e verificare gli artefatti CI; successivamente eseguire test funzionali su una postazione docente e su PC studenti Windows 11.

## Criteri di verifica

- Con 28 PC connessi, la sospensione globale arresta gli aggiornamenti degli schermi su tutte le postazioni.
- Durante la sospensione, chat, quiz e comandi di controllo consentiti restano operativi.
- La ripresa selettiva aggiorna soltanto i PC scelti; gli altri restano esclusi.
- L'intervallo iniziale è 5 secondi e il valore scelto dal docente viene applicato alle connessioni interessate.
- Le risposte ai quiz sono attribuite alla postazione corretta e vengono conteggiate senza duplicazioni.
- Chat e quiz funzionano esclusivamente nella LAN senza servizi cloud.
- Gli installer docente e studente sono distinti; l'agente studente è installabile anche singolarmente.

## Stato

Questa specifica documenta i requisiti approvati e l'ispezione statica iniziale. Non certifica ancora funzionalità implementate, compilazioni riuscite o test su PC reali.
