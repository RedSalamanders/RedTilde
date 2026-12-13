# From field notes to a published survey

Follow the same research project through five diagrams. Compare the
page with the zoomed view in light, dark and high contrast. Changing the zoom
should leave the labels, branches and colors in place.

## T01 — Field notebook

```mermaid
mindmap
  root((Field notes))
    plan(Planning)
      Itinerary
        Coastal route
        Valley route
      Weather
    field(Observations)
      Bird survey
        Dawn calls
        Evening counts
      Plant survey
        Trees
        Grasses
    review(Review)
      Check dates
      Compare counts
    archive(Archive)
      Publish maps
      Store originals
```

Follow each route from Planning to its destination. The two animal counts
belong to Bird survey, and the trees and grasses belong to Plant survey.

## T02 — Checking the counts

```mermaid
flowchart TD
Start([Field notes]) --> Read[Read counts]
Read --> Valid{Complete?}
Valid -->|no| Fix[Ask the observer]
Fix --> Read
Valid -->|yes| Compare[Compare counts]
Compare --> Accept{In range?}
Accept -->|yes| Publish([Publish summary])
Accept -->|no| Review[Review outliers]
Review --> Compare
classDef action fill:#133D6C,color:#FFFFFF,stroke:#638EC4,stroke-width:2px
classDef decision fill:#FFEACA,color:#432706,stroke:#AE6922
class Fix,Review action
class Valid,Accept decision
```

The blue actions and amber decisions have different shapes. High contrast
uses the system palette. Check the two return arrows and the “yes” and “no”
labels while zooming. Copy the drawing as SVG or PNG to check the transparent
canvas outside the shapes.

## T03 — Which survey produced a count?

```mermaid
erDiagram
REGION ||--o{ SITE : contains
TEAM ||--o{ OBSERVER : includes
SITE ||--o{ VISIT : hosts
OBSERVER ||--o{ VISIT : conducts
VISIT ||--o{ COUNT : records
VISIT ||--o{ PHOTO : documents
```

A visit takes place at one site and has one observer. Each count belongs
to one visit, and a visit can have no photos. Follow the site and observer
branches into the visit and check both cardinality markers at each end.

## T04 — Connect the entities in reverse order

```mermaid
erDiagram
SITE
OBSERVER
VISIT
COUNT
PHOTO
OBSERVER ||--o{ VISIT : logs
SITE ||--|{ VISIT : hosts
VISIT }o--|| PHOTO : uses
VISIT ||--o{ COUNT : adds
```

Trace the two relationships into Visit and the two out. Each should have
its own endpoint, with the multiplicity beside the correct entity.

## T05 — Visit through nested stages

```mermaid
flowchart LR
Intake -->|book| Arrival
subgraph Visit[Visit]
    subgraph Field[At the site]
        Arrival --> Count
    end
    Count --> Check
end
Check -->|publish| Report
Report --> Archive
```

Follow the horizontal line through the two frames. The entry and exit
labels should clear the borders. Switch to Split to inspect the same path
in a narrow pane.
