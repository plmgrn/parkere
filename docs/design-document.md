# [Application name] – Design Document

COMP.SE.110 Software Design, 2026–2027
Group: [group name/number]
Members: [Name 1], [Name 2], [Name 3], [Name 4]
Version: Prototype (proto-version), 23.10.2026

---

## 1. Overview

<!-- 2–4 sentences: what the application does, for whom, and why the chosen data is worth combining. -->

## 2. Prototype

<!-- State which option you chose (1: UI sketch, 2: rough implementation, 3: something in between).
Add screenshots and link to Figma or the prototype code. Show transitions between views. -->

**Prototype type:** [Option 1 / 2 / 3]

**Link:** [Figma link / path in repository]

### 2.1 Views

![Main view](images/main-view.png)

<!-- Briefly describe each view and how the user moves between them. -->

### 2.2 How the prototype covers the requirements

| Requirement | How it is shown in the prototype |
|---|---|
| Data from multiple APIs | |
| Data combined meaningfully | |
| Visualizations (graphs, maps, …) | |
| User can adjust parameters (date, location, …) | |
| User can select which data is shown | |

## 3. Use case and data sources

### 3.1 Use case

<!-- Describe what the user does with the application, step by step. -->

### 3.2 Data sources

| API | Data used | Format | Authentication | Notes |
|---|---|---|---|---|
| [API 1] | | JSON/XML | None | |
| [API 2] | | | | |

### 3.3 Combining the data

<!-- How the data from different sources is linked (e.g. by location and time) and what the combination tells the user. -->

### 3.4 API testing

<!-- What you tested and how (e.g. scripts/ folder), and what you found: limits, response sizes, problems. -->

## 4. Technologies

| Area | Technology | Version | Reason |
|---|---|---|---|
| Core language | C++ | C++17/20 | |
| Build system | CMake | | |
| UI framework | | | |
| HTTP / JSON | | | |
| Visualization | | | |
| Unit testing | | | |
| Version control | Git, GitHub | | |
| AI tools | | | See section 7 |

## 5. Architecture

### 5.1 Main components

| Component | Responsibility |
|---|---|
| UI / View | Displays views and visualizations, takes user input |
| Controller | Handles user actions, coordinates data fetching |
| Data source interface | Common interface for all APIs, makes adding new sources easy |
| API clients ([API 1], [API 2]) | Fetch and parse data from each API |
| Data model | Combined, source-independent data representation |
| Visualization | Turns model data into charts/maps |

### 5.2 Component diagram

```mermaid
flowchart LR
    UI[UI / View] --> C[Controller]
    C --> DS[DataSource interface]
    DS --> A1[API 1 client]
    DS --> A2[API 2 client]
    A1 --> M[Data model]
    A2 --> M
    M --> V[Visualization]
    V --> UI
```

### 5.3 Interaction example

<!-- Sequence diagram of one key flow, e.g. the user changes the date and the views update. -->

```mermaid
sequenceDiagram
    actor User
    participant UI
    participant Controller
    participant API1 as API 1 client
    participant API2 as API 2 client
    participant Model

    User->>UI: Select date / location
    UI->>Controller: requestData(params)
    Controller->>API1: fetch(params)
    Controller->>API2: fetch(params)
    API1-->>Model: parsed data
    API2-->>Model: parsed data
    Model-->>UI: combined data
    UI-->>User: Updated visualization
```

### 5.4 Extensibility

<!-- How a new API or new data type is added (e.g. implement the DataSource interface and register it). Mention design patterns you plan to use. -->

## 6. Division of labour

### 6.1 Prototype and initial design

| Member | Contribution |
|---|---|
| [Name 1] | |
| [Name 2] | |
| [Name 3] | |
| [Name 4] | |

### 6.2 Responsibilities going forward

| Member | Components / subsystems |
|---|---|
| [Name 1] | |
| [Name 2] | |
| [Name 3] | |
| [Name 4] | |

## 7. Use of AI tools

| Tool | Used by | Used for | How the output was checked |
|---|---|---|---|
| | | | |

<!-- Be specific: which parts were AI-assisted, what prompts were used in general terms, and what you changed. Keep logs/prompts available in case the TA asks. -->

## 8. Open questions and next steps

<!-- Decisions still open, risks, questions for the TA meeting. -->
