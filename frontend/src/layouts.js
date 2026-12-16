import clock from '../../marketplace/layouts/minimal-clock.json' with {type:'json'}
import water from '../../marketplace/layouts/hydration.json' with {type:'json'}
import monitor from '../../marketplace/layouts/system-monitor.json' with {type:'json'}
import counter from '../../marketplace/layouts/counter.json' with {type:'json'}
import day from '../../marketplace/layouts/day-ring.json' with {type:'json'}
import motto from '../../marketplace/layouts/motto.json' with {type:'json'}
import {layoutPackage} from './layout.js'

export const layouts=[
  layoutPackage(clock,'Zeit','#80baff','Uhrzeit und Tagesfortschritt mit optionalem Datum.'),
  layoutPackage(water,'Gesundheit','#60ccff','Jeder Klick zählt ein Glas. Der Zähler startet am nächsten Tag neu.'),
  layoutPackage(monitor,'System','#7ae7bd','Freier Arbeitsspeicher, WLAN-Signal und Laufzeit.'),
  {...layoutPackage(counter,'Fokus','#ffb381','Zähle per Klick mit einstellbarer Schrittweite.'),title:'Klickzähler'},
  layoutPackage(day,'Zeit','#63edc1','Ein Ring zeigt, wie viel vom Tag vergangen ist.'),
  layoutPackage(motto,'Fokus','#c5a4ff','Deine persönliche Botschaft in zwei Zeilen.')
]
